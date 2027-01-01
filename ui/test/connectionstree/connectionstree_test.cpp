/*
  Q Light Controller Plus - Test Unit
  connectionstree_test.cpp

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

#include <QTreeWidget>
#include "../common/fixtureeditor.h"
#include <QLineEdit>
#include <QCheckBox>
#include <QLabel>
#include <QTimer>
#include <QtTest>
#include <QSignalSpy>
#include <QScrollBar>
#include <QMenu>
#include <QDir>
#include <QVBoxLayout>
#include <QBuffer>
#include <QXmlStreamWriter>
#include <QXmlStreamReader>
#include <QRegularExpression>
#include <QPainter>
#include <QSettings>
#include <QSplitter>
#include <QContextMenuEvent>
#include <QInputDialog>
#include <QMessageBox>
#include <QListWidget>
#include <QComboBox>
#include <QSpinBox>
#include <QPushButton>
#include <QStackedWidget>
#include <QToolButton>
#include <QScrollArea>
#include <QScopeGuard>
#include <QPointer>
#include <QToolTip>
#include <QHelpEvent>
#include <QMouseEvent>
#include <QtMath>
#include <QShortcut>

// Their public faces only: included before the define below.
#include "controllertestpanel.h"
#include "controlsurfaceswindow.h"
#include "controlsurfaceboards.h"
#include "focuscontrolmap.h"
#include "gamepadrole.h"
#include "padnames.h"
#include <QListWidget>
#include "patchlistdialog.h"

#include "../../../engine/test/common/stdprelude.h"
#define protected public
#define private public

#include "connectionstree_test.h"
#include "programmercontroller.h"
#include "padrun.h"
#include "controllerjobs.h"
#include "connectionstree.h"
#include "app.h"
#include "apputil.h"
#include "universeoutputview.h"
#include "fixture.h"
#include "testchannels.h"
#include "qlcfixturedef.h"
#include "qlcfixturemode.h"
#include "qlcchannel.h"
#include "qlcfixturedefcache.h"
#include "iopluginstub.h"
#include "ioplugincache.h"
#include "inputoutputmap.h"
#include "outputpatch.h"
#include "patchundo.h"
#include "controlmap.h"
#include "universe.h"
#include "qlcfile.h"
#include "doc.h"
#include "showoperate.h"
#include "apputil.h"
#include "showstatus.h"
#include "networkroute.h"
#include "inputoutputmanager.h"
#include "patchlock.h"
#include "connectioneditor.h"
#include "wledconfigcheck.h"
#include "inputoutputpatcheditor.h"
#include "qlcinputprofile.h"
#include "inputpatch.h"

#undef private
#undef protected

/* The tree stores its row metadata in item data roles defined privately in
   connectionstree.cpp. Mirrored here rather than exported: they are an
   internal encoding, and a test that needs them is by definition reaching
   inside. Kept adjacent in value order so a drift shows up as a failure
   rather than as silently reading the wrong role. */
#define ROLE_KIND       (Qt::UserRole + 1)
#define ROLE_PLUGIN     (Qt::UserRole + 2)
#define ROLE_LINE       (Qt::UserRole + 3)
#define ROLE_UNIVERSE   (Qt::UserRole + 4)
#define ROLE_OUTPUT     (Qt::UserRole + 5)
#define ROLE_ADDRESS    (Qt::UserRole + 6)
#define ROLE_PORTADDR   (Qt::UserRole + 7)
#define ROLE_LINENAME   (Qt::UserRole + 8)
#define ROLE_LEGPICK    (Qt::UserRole + 9)
#define ROLE_LEGINDEX   (Qt::UserRole + 10)
#define ROLE_LEGID      (Qt::UserRole + 11)

#define KIND_PLUGIN   1
#define KIND_LINE     2
#define KIND_DEVICE   3
#define KIND_PORT     4
#define KIND_UNIVERSE 5
#define KIND_UNPATCHED_UNIVERSE 6
#define KIND_SHOWCONTROL_BRANCH 9
#define KIND_OUTPUT_LEG 18

#define COL_NAME    0
#define COL_DETAIL  1
#define COL_CARRIES 2
#define COL_OUTPUT   3
#define COL_IP       4
#define COL_U        5
#define COL_MODE     6
#define COL_INPUT    7
#define COL_PROFILE  8
#define COL_FEEDBACK 9
#define COL_PT       10
#define COL_PROTO    11

#define TESTPLUGINDIR "../../../engine/test/iopluginstub"

static QDir testPluginDir()
{
    QDir dir(TESTPLUGINDIR);
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtPlugin));
    return dir;
}

/** Every item in the tree, depth first. */
static QList<QTreeWidgetItem *> allItems(QTreeWidget *tree)
{
    QList<QTreeWidgetItem *> out, stack;
    for (int i = 0; i < tree->topLevelItemCount(); i++)
        stack << tree->topLevelItem(i);
    while (stack.isEmpty() == false)
    {
        QTreeWidgetItem *it = stack.takeFirst();
        out << it;
        for (int c = 0; c < it->childCount(); c++)
            stack << it->child(c);
    }
    return out;
}

static QList<QTreeWidgetItem *> itemsOfKind(QTreeWidget *tree, int kind)
{
    QList<QTreeWidgetItem *> out;
    foreach (QTreeWidgetItem *it, allItems(tree))
    {
        if (it->data(COL_NAME, ROLE_KIND).toInt() == kind)
            out << it;
    }
    return out;
}

static QTreeWidgetItem *itemWithAddress(QTreeWidget *tree, const QString &addr)
{
    foreach (QTreeWidgetItem *it, allItems(tree))
    {
        if (it->data(COL_NAME, ROLE_KIND).toInt() == KIND_DEVICE
                && it->data(COL_NAME, ROLE_ADDRESS).toString() == addr)
            return it;
    }
    return NULL;
}

static IOPluginStub *stubOf(Doc *doc)
{
    if (doc->ioPluginCache() == NULL || doc->ioPluginCache()->plugins().isEmpty())
        return NULL;
    return static_cast<IOPluginStub *>(doc->ioPluginCache()->plugins().at(0));
}

/** A discovered node on the given line. */
static QLCIOPlugin::Device makeDevice(quint32 line, const QString &name,
                                      const QString &address)
{
    QLCIOPlugin::Device d;
    d.line = line;
    d.name = name;
    d.address = address;
    d.hardwareId = "AA:BB:CC:DD:EE:FF";
    d.detail = "firmware 14";
    d.rdmCapable = true;
    return d;
}

void ConnectionsTree_Test::initTestCase()
{
    m_doc = NULL;
}

void ConnectionsTree_Test::cleanupTestCase()
{
}

void ConnectionsTree_Test::init()
{
    m_doc = new Doc(this);
    m_doc->ioPluginCache()->load(testPluginDir());
    QVERIFY2(m_doc->ioPluginCache()->plugins().isEmpty() == false,
             "the I/O plugin stub did not load -- check TESTPLUGINDIR");
    IOPluginStub *stub = stubOf(m_doc);
    QVERIFY(stub != NULL);
    stub->init();   // reset the scenario knobs between tests
}

void ConnectionsTree_Test::cleanup()
{
    /* "By universe" is remembered across sessions; a test that turned it on
       must not leave every later test looking at the universe list. */
    QSettings().setValue(QStringLiteral("connections/byUniverse"), false);
    QSettings().remove(QStringLiteral("connections/universeColumns"));
    QSettings().remove(QStringLiteral("connections/universeColumns2"));
    QSettings().remove(QStringLiteral("connections/sortColumn"));
    QSettings().remove(QStringLiteral("connections/sortDescending"));
    ConnectionsTree::setArrivalScanEnabled(true);
    delete m_doc;
    m_doc = NULL;
}

/****************************************************************************
 * Construction and the rebuild contract
 ****************************************************************************/

void ConnectionsTree_Test::theMapSaysSendingOnlyWithAnOutput()
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    IOPluginStub *stub = stubOf(m_doc);
    UniverseOutputView map(m_doc);
    map.setUniverse(0);
    const QString name = iom->getUniverseNameByIndex(0);
    QCOMPARE(map.m_headerText, name + QStringLiteral(" — not patched: preview only"));
    // Patched with the map open: at once.
    QVERIFY(iom->setOutputPatch(0, stub->name(), QString(), 1, false, 0));
    QCOMPARE(map.m_headerText, name + QStringLiteral(" — sending"));
    // Another universe's output is not this one's.
    map.setUniverse(1);
    QVERIFY2(map.m_headerText.endsWith(QStringLiteral(" — not patched: preview only")), qPrintable(map.m_headerText));
    // Kept for a line that isn't here now (another network, a cable out).
    Universe::OfflinePatch out;
    out.tag = Universe::OutputPatchTag;
    out.plugin = stub->name();
    out.uid = QStringLiteral("172.18.2.219");
    out.line = 9;
    iom->loadPatch(1, out);
    QVERIFY(iom->outputPatch(1, 0) != nullptr && iom->outputPatch(1, 0)->isPending());
    map.setUniverse(0);
    map.setUniverse(1);
    QVERIFY2(map.m_headerText.endsWith(QStringLiteral(" — its output isn't here: preview only")),
             qPrintable(map.m_headerText));
}

void ConnectionsTree_Test::initial()
{
    ConnectionsTree tree(m_doc);

    QVERIFY(tree.m_tree != NULL);
    QVERIFY(tree.m_status != NULL);
    QVERIFY(tree.m_showUnused != NULL);
    QVERIFY(tree.m_rescan != NULL);
    QVERIFY(tree.m_showUnused->isChecked() == false);

    // The constructor refreshes once, so the tree is usable before it is shown.
    QVERIFY(tree.m_populatedOnce == true);

    // The timer belongs to showEvent, not the constructor: a tab nobody has
    // opened must not be rebuilding itself every five seconds.
    QVERIFY(tree.m_refreshTimer != NULL);
    QVERIFY(tree.m_refreshTimer->isActive() == false);
}

void ConnectionsTree_Test::refreshLeavesEditingEnabled()
{
    ConnectionsTree tree(m_doc);

    // m_rebuilding suppresses slotItemChanged while rows are rewritten. If a
    // refresh ever returns with it still set, every inline rename silently
    // stops committing for the rest of the session.
    QVERIFY(tree.m_rebuilding == false);
    tree.refresh();
    QVERIFY(tree.m_rebuilding == false);
}

/****************************************************************************
 * Visibility gating
 ****************************************************************************/

void ConnectionsTree_Test::timerOnlyRunsWhileVisible()
{
    ConnectionsTree tree(m_doc);
    QVERIFY(tree.m_refreshTimer->isActive() == false);

    tree.show();
    QVERIFY(tree.m_refreshTimer->isActive() == true);

    tree.hide();
    QVERIFY(tree.m_refreshTimer->isActive() == false);

    tree.show();
    QVERIFY(tree.m_refreshTimer->isActive() == true);
}

void ConnectionsTree_Test::firstShowRescansAndRestartsTheClock()
{
    IOPluginStub *stub = stubOf(m_doc);
    ConnectionsTree tree(m_doc);

    QCOMPARE(stub->m_rescanCalled, 0);
    QVERIFY(tree.m_shownOnce == false);

    tree.show();

    // Arriving at the tab is the moment to go looking: an interface with
    // nothing patched is never polled otherwise.
    QVERIFY(tree.m_shownOnce == true);
    QVERIFY(stub->m_rescanCalled > 0);

    // A second show must not re-poll; only the first arrival is an event.
    const int after = stub->m_rescanCalled;
    tree.hide();
    tree.show();
    QCOMPARE(stub->m_rescanCalled, after);
}

void ConnectionsTree_Test::arrivalScanWaitsForTheOperator()
{
    IOPluginStub *stub = stubOf(m_doc);

    // As at startup: the tab a show reopens on is shown before anyone chose it.
    ConnectionsTree::setArrivalScanEnabled(false);
    ConnectionsTree tree(m_doc);
    tree.show();
    QVERIFY(tree.m_shownOnce == true);
    QCOMPARE(stub->m_rescanCalled, 0);

    // The operator's own arrival, after startup: one poll, then no more.
    ConnectionsTree::setArrivalScanEnabled(true);
    tree.hide();
    tree.show();
    QCOMPARE(stub->m_rescanCalled, 1);
    tree.hide();
    tree.show();
    QCOMPARE(stub->m_rescanCalled, 1);

    // Rescan by hand always polls, whatever the arrival setting.
    ConnectionsTree::setArrivalScanEnabled(false);
    tree.slotRescan();
    QCOMPARE(stub->m_rescanCalled, 2);
}

/****************************************************************************
 * Rescan
 ****************************************************************************/

void ConnectionsTree_Test::rescanReachesEveryPlugin()
{
    IOPluginStub *stub = stubOf(m_doc);
    ConnectionsTree tree(m_doc);

    QCOMPARE(stub->m_rescanCalled, 0);
    tree.slotRescan();

    // The button drives QLCIOPlugin::rescan() on every plugin. USB plugins
    // implement it and used to be skipped entirely, so freshly plugged
    // hardware never appeared without restarting the app.
    QCOMPARE(stub->m_rescanCalled, 1);
}

/****************************************************************************
 * Which lines are worth showing
 ****************************************************************************/

void ConnectionsTree_Test::unpatchedLineIsHiddenByDefault()
{
    IOPluginStub *stub = stubOf(m_doc);
    stub->m_linesAreHardware = false;

    ConnectionsTree tree(m_doc);
    tree.refresh();

    // Nothing patched, nothing heard, not hardware: a stock build exposes
    // dozens of such lines and listing them buries the ones that matter.
    QCOMPARE(itemsOfKind(tree.m_tree, KIND_LINE).count(), 0);
}

void ConnectionsTree_Test::hardwareLineIsShownWithoutAPatch()
{
    IOPluginStub *stub = stubOf(m_doc);
    stub->m_linesAreHardware = true;

    ConnectionsTree tree(m_doc);
    tree.refresh();

    // For a plugin whose lines ARE its hardware, existing is the discovery.
    // This is the DMXKing case: enumerated at startup, then filtered away.
    QCOMPARE(itemsOfKind(tree.m_tree, KIND_LINE).count(), stub->m_lineCount);
}

void ConnectionsTree_Test::newlyAppearedLineIsShown()
{
    IOPluginStub *stub = stubOf(m_doc);
    stub->m_linesAreHardware = false;
    stub->m_lineCount = 2;

    ConnectionsTree tree(m_doc);
    tree.refresh();     // baseline: two lines, both filtered away
    QCOMPARE(itemsOfKind(tree.m_tree, KIND_LINE).count(), 0);
    QVERIFY(tree.m_linesBaselined == true);

    stub->m_lineCount = 3;
    tree.refresh();

    // Appearing IS the event. Exactly the new line shows; the two that were
    // already there stay filtered.
    QList<QTreeWidgetItem *> lines = itemsOfKind(tree.m_tree, KIND_LINE);
    QCOMPARE(lines.count(), 1);
    QCOMPARE(lines.at(0)->data(COL_NAME, ROLE_LINENAME).toString(),
             QString("3: Stub 3"));

    // ...and it stays visible rather than blinking out on the next tick.
    tree.refresh();
    QCOMPARE(itemsOfKind(tree.m_tree, KIND_LINE).count(), 1);

    // Leaving the tab is the end of "new".
    tree.show();
    tree.hide();
    QVERIFY(tree.m_newLines.isEmpty());
}

void ConnectionsTree_Test::showUnusedRevealsEverything()
{
    IOPluginStub *stub = stubOf(m_doc);
    stub->m_linesAreHardware = false;

    ConnectionsTree tree(m_doc);
    QCOMPARE(itemsOfKind(tree.m_tree, KIND_LINE).count(), 0);

    tree.m_showUnused->setChecked(true);   // toggled() is wired to refresh()
    QCOMPARE(itemsOfKind(tree.m_tree, KIND_LINE).count(), stub->m_lineCount);
}

/****************************************************************************
 * Discovered and hand-declared targets
 ****************************************************************************/

void ConnectionsTree_Test::discoveredDeviceAppearsUnderItsLine()
{
    IOPluginStub *stub = stubOf(m_doc);
    stub->m_devices << makeDevice(1, "CR041R", "172.18.2.10");

    ConnectionsTree tree(m_doc);
    tree.refresh();

    QTreeWidgetItem *dev = itemWithAddress(tree.m_tree, "172.18.2.10");
    QVERIFY(dev != NULL);

    // Under the line it was heard on, which is under its protocol. A node
    // filed under the wrong interface is worse than no node at all.
    QVERIFY(dev->parent() != NULL);
    QCOMPARE(dev->parent()->data(COL_NAME, ROLE_KIND).toInt(), KIND_LINE);
    QCOMPARE(dev->parent()->data(COL_NAME, ROLE_LINE).toUInt(), quint32(1));
    QVERIFY(dev->parent()->parent() != NULL);
    QCOMPARE(dev->parent()->parent()->data(COL_NAME, ROLE_KIND).toInt(), KIND_PLUGIN);
}

void ConnectionsTree_Test::manualTargetIsRendered()
{
    IOPluginStub *stub = stubOf(m_doc);
    m_doc->inputOutputMap()->addManualTarget(stub->name(), 0, "172.18.2.99");

    ConnectionsTree tree(m_doc);
    tree.refresh();

    QTreeWidgetItem *dev = itemWithAddress(tree.m_tree, "172.18.2.99");
    QVERIFY2(dev != NULL, "a hand-declared target must render even though "
                          "nothing has ever answered from it");
    QVERIFY(dev->text(COL_DETAIL).contains("not heard from"));
}

void ConnectionsTree_Test::discoveredTargetWinsOverManualOne()
{
    IOPluginStub *stub = stubOf(m_doc);
    m_doc->inputOutputMap()->addManualTarget(stub->name(), 0, "172.18.2.10");
    stub->m_devices << makeDevice(0, "CR041R", "172.18.2.10");

    ConnectionsTree tree(m_doc);
    tree.refresh();

    // One row, not two. A hand-declared target has no MAC, so the address|MAC
    // dedup key could never match the discovered one -- the manual entry would
    // otherwise sit next to the real node as a duplicate.
    int count = 0;
    foreach (QTreeWidgetItem *it, itemsOfKind(tree.m_tree, KIND_DEVICE))
    {
        if (it->data(COL_NAME, ROLE_ADDRESS).toString() == "172.18.2.10")
            count++;
    }
    QCOMPARE(count, 1);

    // And it is the live one: the discovered name, not the bare address.
    QTreeWidgetItem *dev = itemWithAddress(tree.m_tree, "172.18.2.10");
    QVERIFY(dev != NULL);
    QVERIFY(dev->text(COL_NAME).contains("CR041R"));
}

void ConnectionsTree_Test::manualTargetPortsAreRendered()
{
    IOPluginStub *stub = stubOf(m_doc);
    InputOutputMap *iom = m_doc->inputOutputMap();
    iom->addManualTarget(stub->name(), 0, "172.18.2.99");
    iom->addManualPort("172.18.2.99", 0x011);   // net 0, sub 1, universe 1
    iom->addManualPort("172.18.2.99", 0x012);

    ConnectionsTree tree(m_doc);
    tree.refresh();

    QTreeWidgetItem *dev = itemWithAddress(tree.m_tree, "172.18.2.99");
    QVERIFY(dev != NULL);
    QCOMPARE(dev->childCount(), 2);

    // Shown in Art-Net's own net:subnet:universe terms, which is what is
    // printed on the node's panel, not the packed 15-bit number.
    QCOMPARE(dev->child(0)->text(COL_DETAIL), QString("universe 0:1:1"));
    QCOMPARE(dev->child(0)->data(COL_NAME, ROLE_PORTADDR).toUInt(), quint32(0x011));
    QCOMPARE(dev->child(1)->text(COL_DETAIL), QString("universe 0:1:2"));
}

/****************************************************************************
 * Labels
 ****************************************************************************/

void ConnectionsTree_Test::lineAliasIsShownOnTheRow()
{
    IOPluginStub *stub = stubOf(m_doc);
    stub->m_linesAreHardware = true;
    stub->m_lineDescriptions.insert(0, "en0");

    ConnectionsTree tree(m_doc);
    tree.refresh();

    QList<QTreeWidgetItem *> lines = itemsOfKind(tree.m_tree, KIND_LINE);
    QVERIFY(lines.isEmpty() == false);

    // With no alias, the plugin's own description leads.
    QVERIFY(lines.at(0)->text(COL_NAME).startsWith("en0 ("));
    // The identity stays visible: it is what the patch stores.
    QVERIFY(lines.at(0)->text(COL_NAME).contains("1: Stub 1"));

    m_doc->inputOutputMap()->setLineAlias(stub->name(), "1: Stub 1", "FOH rack");
    tree.refresh();

    lines = itemsOfKind(tree.m_tree, KIND_LINE);
    QVERIFY(lines.at(0)->text(COL_NAME).startsWith("FOH rack ("));
    QVERIFY(lines.at(0)->text(COL_NAME).contains("1: Stub 1"));
}

void ConnectionsTree_Test::anAbsentInputDeviceIsShownNotConnected()
{
    /* A pad patched as universe 1's input goes to sleep: its line is not
       silently missing, it is there, greyed, saying so -- and back as a
       real line when the pad is. */
    const QString pad = QStringLiteral("DualSense Wireless Controller (aa-bb)");
    IOPluginStub *stub = stubOf(m_doc);
    stub->m_linesAreHardware = true;
    stub->m_lineNames = QStringList() << pad;
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setInputPatch(0, stub->name(), QString(), 0));

    ConnectionsTree tree(m_doc);
    stub->m_lineNames = QStringList() << "Keyboard";
    stub->configure();      // the plugin's rescan
    QVERIFY(iom->inputPatch(0) == NULL);
    tree.refresh();

    QTreeWidgetItem *ghost = NULL;
    foreach (QTreeWidgetItem *it, tree.m_tree->findItems(pad, Qt::MatchExactly | Qt::MatchRecursive, COL_NAME))
        ghost = it;
    QVERIFY2(ghost != NULL, "the absent pad has no row");
    QVERIFY2(ghost->text(COL_DETAIL).contains("not connected"), qPrintable(ghost->text(COL_DETAIL)));
    QCOMPARE(ghost->childCount(), 1);
    QCOMPARE(ghost->child(0)->data(COL_NAME, ROLE_UNIVERSE).toUInt(), quint32(0));
    QVERIFY(ghost->child(0)->text(COL_DETAIL).contains("not connected"));
    // Not filed as an unpatched universe as well.
    foreach (QTreeWidgetItem *it, tree.m_tree->findItems("Unpatched", Qt::MatchExactly | Qt::MatchRecursive, COL_NAME))
        for (int i = 0; i < it->childCount(); i++)
            QVERIFY(it->child(i)->data(COL_NAME, ROLE_UNIVERSE).toUInt() != 0);

    // Back: a real line again, carrying the universe.
    stub->m_lineNames = QStringList() << "Keyboard" << pad;
    stub->configure();
    QVERIFY(iom->inputPatch(0) != NULL);
    tree.refresh();
    bool real = false;
    foreach (QTreeWidgetItem *it, itemsOfKind(tree.m_tree, KIND_LINE))
        if (it->data(COL_NAME, ROLE_LINENAME).toString() == pad)
            real = it->text(COL_DETAIL).contains("not connected") == false;
    QVERIFY(real);
    foreach (QTreeWidgetItem *it, tree.m_tree->findItems(pad, Qt::MatchExactly | Qt::MatchRecursive, COL_NAME))
        QVERIFY(it->text(COL_DETAIL).contains("not connected") == false);
}

void ConnectionsTree_Test::aControllerSlotListsItsDevices()
{
    /* A universe whose input may come from any of several pads: each is
       listed under the universe's input row, in order, saying which is in
       use -- whichever pad that is, here or away. */
    const QString pad = QStringLiteral("DualSense Wireless Controller (aa-bb)");
    const QString xbox = QStringLiteral("Xbox Wireless Controller (0b13)");
    IOPluginStub *stub = stubOf(m_doc);
    stub->m_linesAreHardware = true;
    stub->m_lineNames = QStringList() << pad;
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setInputPatch(0, stub->name(), QString(), 0));
    QVERIFY(iom->addInputSlotDevice(0, stub->name(), xbox));

    ConnectionsTree tree(m_doc);
    tree.refresh();
    auto slotRows = [&tree]() {
        QList<QTreeWidgetItem *> rows;
        foreach (QTreeWidgetItem *it, allItems(tree.m_tree))
            if (it->data(COL_NAME, ROLE_KIND).toInt() == 11)   // KIND_SLOTDEVICE
                rows << it;
        return rows;
    };
    QList<QTreeWidgetItem *> rows = slotRows();
    QCOMPARE(rows.count(), 2);
    QCOMPARE(rows.at(0)->text(COL_NAME), QString("1. %1").arg(pad));
    QVERIFY2(rows.at(0)->text(COL_DETAIL).startsWith("in use"), qPrintable(rows.at(0)->text(COL_DETAIL)));
    QCOMPARE(rows.at(1)->text(COL_NAME), QString("2. %1").arg(xbox));
    QVERIFY(rows.at(1)->text(COL_DETAIL).startsWith("not connected"));
    QCOMPARE(rows.at(1)->data(COL_NAME, ROLE_LINE).toInt(), 1);
    QCOMPARE(rows.at(0)->parent()->data(COL_NAME, ROLE_UNIVERSE).toUInt(), quint32(0));

    // The DualSense away, the Xbox pad here: it is in use, still second.
    stub->m_lineNames = QStringList() << xbox;
    stub->configure();
    tree.refresh();
    rows = slotRows();
    QCOMPARE(rows.count(), 2);
    QVERIFY(rows.at(0)->text(COL_DETAIL).startsWith("not connected"));
    QVERIFY(rows.at(1)->text(COL_DETAIL).startsWith("in use"));

    // Both away: listed under the greyed universe all the same.
    stub->m_lineNames = QStringList() << "Keyboard";
    stub->configure();
    tree.refresh();
    rows = slotRows();
    QCOMPARE(rows.count(), 2);
    QVERIFY(rows.at(0)->text(COL_DETAIL).startsWith("not connected"));
    QVERIFY(rows.at(1)->text(COL_DETAIL).startsWith("not connected"));
}

void ConnectionsTree_Test::testControllerOpensThePictureOnIt()
{
    /* Right-click a controller under a universe's input: one item, Set Up
       in Control Surfaces…, opens Control ▸ Control Surfaces… on that
       controller (board Q417 A): its row picked, its test on it. The
       patch stays here; its jobs and test are there. */
    const QString xbox = QStringLiteral("Xbox Wireless Controller (0b13)");
    const QString pad = QStringLiteral("DualSense Wireless Controller (aa-bb)");
    IOPluginStub *stub = stubOf(m_doc);
    stub->m_linesAreHardware = true;
    stub->m_lineNames = QStringList() << xbox << pad;
    stub->m_connectionInfo = { { 0, QStringLiteral("USB") }, { 1, QStringLiteral("Bluetooth") } };
    auto restore = qScopeGuard([stub]() {
        stub->m_connectionInfo.clear();
        if (ControllerTestPanel *d = ControllerTestPanel::instance())
            d->window()->close();
        QApplication::processEvents();
    });
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setInputPatch(0, stub->name(), QString(), 0));
    QVERIFY(iom->addInputSlotDevice(0, stub->name(), pad));

    ConnectionsTree tree(m_doc);
    tree.refresh();
    tree.m_tree->expandAll();
    QTreeWidgetItem *row = NULL;
    foreach (QTreeWidgetItem *it, allItems(tree.m_tree))
        if (it->data(COL_NAME, ROLE_KIND).toInt() == 11 && it->text(COL_NAME).endsWith(pad))  // KIND_SLOTDEVICE
            row = it;
    QVERIFY(row != NULL);
    tree.m_tree->scrollToItem(row);

    const QString item = QString::fromUtf8("Set Up in Control Surfaces…");
    QStringList items;
    QTimer::singleShot(0, [&items, item]() {
        QMenu *m = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        if (m == NULL)
            return;
        QAction *chosen = NULL;
        foreach (QAction *a, m->actions())
        {
            items << a->text();
            if (a->text() == item)
                chosen = a;
        }
        if (chosen == NULL)
        {
            m->close();
            return;
        }
        m->setActiveAction(chosen);
        QTest::keyClick(m, Qt::Key_Return);
    });
    tree.slotContextMenu(tree.m_tree->visualItemRect(row).center());
    QApplication::processEvents();

    // One item where Test Controller and Jobs… and Check Mapping… were.
    QVERIFY2(items.contains(item), qPrintable(items.join(" | ")));
    QVERIFY2(!items.contains(QString::fromUtf8("Check Mapping…")), qPrintable(items.join(" | ")));
    QVERIFY2(!items.contains(QString::fromUtf8("Test Controller and Jobs…")), qPrintable(items.join(" | ")));
    ControllerTestPanel *dlg = ControllerTestPanel::instance();
    QVERIFY(dlg != NULL);
    ControlSurfacesWindow *win = qobject_cast<ControlSurfacesWindow *>(dlg->window());
    QVERIFY(win != NULL && win->isVisible());
    QCOMPARE(win->currentTab(), ControlSurfacesWindow::BoardsTab);
    // Its row picked on the Boards tab, the test on that controller.
    ControlSurfaceBoards *boards = win->boards();
    const int picked = boards->currentRow();
    QVERIFY(picked >= 0);
    QVERIFY(boards->board(picked).pad);
    QCOMPARE(boards->board(picked).device, pad);
    QCOMPARE(dlg->shownController(), pad);
    QWidget *picture = dlg->findChild<QWidget *>(QStringLiteral("controllerTestPicture"));
    QVERIFY(picture != NULL && picture->isVisibleTo(win));
    QVERIFY(dlg->mappingCheck() == NULL);          // no walk: just the picture
    QVERIFY(m_doc->programmer()->padRun()->isTesting());
    // Another row ends the test: the pad is the runner's again.
    QPointer<ControllerTestPanel> gone(dlg);
    boards->setCurrentRow(picked == 0 ? 1 : 0);
    QVERIFY(gone.isNull());
    QVERIFY(!m_doc->programmer()->padRun()->isTesting());
    win->close();
}

void ConnectionsTree_Test::testControllerJobsAreSetFromIt()
{
    /* Two pads of one model, no address in either name: told apart by
       their ports. Each is a row of Control ▸ Control Surfaces…'s Boards tab
       with its own jobs (board Q417 A); the second's are set there. */
    const QString pad = QStringLiteral("Wireless Controller");
    IOPluginStub *stub = stubOf(m_doc);
    stub->m_linesAreHardware = true;
    stub->m_lineNames = QStringList() << pad << pad;
    stub->m_connectionInfo = { { 0, QStringLiteral("USB") }, { 1, QStringLiteral("USB") } };
    stub->m_lineLocations = { { 0, QStringLiteral("USB 14200000") }, { 1, QStringLiteral("USB 14300000") } };
    ControllerJobs *jobs = m_doc->programmer()->controllerJobs();
    QPointer<ControlSurfacesWindow> win;
    auto restore = qScopeGuard([stub, jobs, &win]() {
        stub->m_connectionInfo.clear();
        stub->m_lineLocations.clear();
        jobs->resetAll();
        if (win != nullptr)
            win->close();
        QApplication::processEvents();
    });
    jobs->resetAll();
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setInputPatch(0, stub->name(), QString(), 0));
    QVERIFY(iom->setInputPatch(1, stub->name(), QString(), 1));

    const QString first = ControllerJobs::identityOf(stub, 0);
    const QString second = ControllerJobs::identityOf(stub, 1);
    QVERIFY(first != second);
    QCOMPARE(jobs->identityOfUniverse(1), second);

    win = ControlSurfacesWindow::open(m_doc, nullptr, ControlSurfacesWindow::BoardsTab);
    ControlSurfaceBoards *boards = win->boards();
    // Each pad a row, named apart by its port; picking one starts no test.
    int rowFirst = -1, rowSecond = -1;
    for (int i = 0; i < boards->rowCount(); ++i)
    {
        if (!boards->board(i).pad)
            continue;
        if (boards->board(i).identity == first)
            rowFirst = i;
        else if (boards->board(i).identity == second)
            rowSecond = i;
    }
    QVERIFY(rowFirst >= 0 && rowSecond >= 0);
    const QString textFirst = boards->rowText(rowFirst);
    const QString textSecond = boards->rowText(rowSecond);
    QVERIFY2(textFirst != textSecond, qPrintable(textFirst + " | " + textSecond));
    QVERIFY2(textSecond.contains("USB port 14300000"), qPrintable(textSecond));
    QCOMPARE(boards->itemOf(rowSecond)->text(1), QString());        // connected: nothing to say beside it
    QCOMPARE(boards->board(rowSecond).section, ControlSurfaceBoards::Controllers);
    QCOMPARE(boards->itemOf(rowSecond)->parent(), boards->sectionItem(ControlSurfaceBoards::Controllers));
    boards->setCurrentRow(rowSecond);
    QVERIFY(win->controllerTest() == nullptr);
    QVERIFY(!m_doc->programmer()->padRun()->isTesting());
    QLabel *known = boards->knownAsLabel(rowSecond);
    QVERIFY(known != nullptr && known->isVisibleTo(win));
    QCOMPARE(known->text(), QStringLiteral("Known as: USB port 14300000"));
    // Which of its buttons fire hits, in one line.
    QVERIFY(boards->hitsLabel(rowSecond)->isVisibleTo(win));
    QVERIFY2(boards->hitsLabel(rowSecond)->text().contains("the cue's H1 to H4"), qPrintable(boards->hitsLabel(rowSecond)->text()));
    QVERIFY(boards->testButton(rowSecond) != nullptr && boards->testButton(rowSecond)->isVisibleTo(win));

    // All three on by default, and each switch is its own job.
    for (const ControllerJobs::Job job : ControllerJobs::jobs())
    {
        QCheckBox *box = boards->jobSwitch(rowSecond, int(job));
        QVERIFY(box != nullptr && box->isChecked() && box->isVisibleTo(win));
        QCOMPARE(box->text(), ControllerJobs::jobName(job));
    }
    boards->jobSwitch(rowSecond, ControllerJobs::RunCues)->click();
    QCOMPARE(jobs->jobsOf(second), ControllerJobs::Jobs(ControllerJobs::FollowSpot | ControllerJobs::Focus));
    QCOMPARE(jobs->jobsOf(first), ControllerJobs::Jobs(ControllerJobs::AllJobs));   // the other pad
    QVERIFY(!jobs->has(1, ControllerJobs::RunCues));
    QVERIFY(jobs->has(0, ControllerJobs::RunCues));

    // Saved with this computer: a new store reads it back.
    ControllerJobs again(m_doc);
    QCOMPARE(again.jobsOf(second), jobs->jobsOf(second));
    QCOMPARE(again.saved(), QStringList() << second);

    // The first pad's row: its own switches, all on.
    boards->setCurrentRow(rowFirst);
    QVERIFY(boards->jobSwitch(rowFirst, ControllerJobs::RunCues)->isChecked());
    QCOMPARE(boards->knownAsLabel(rowFirst)->text(), QStringLiteral("Known as: USB port 14200000"));

    // Test This Controller: the test, of this pad, under its page; again ends it.
    boards->testButton(rowFirst)->click();
    ControllerTestPanel *test = win->controllerTest();
    QVERIFY(test != nullptr && test->isVisibleTo(win));
    QCOMPARE(test->shownIdentity(), first);
    QVERIFY(m_doc->programmer()->padRun()->isTesting());
    QCOMPARE(boards->testButton(rowFirst)->text(), QStringLiteral("Stop Test"));
    boards->testButton(rowFirst)->click();
    QVERIFY(win->controllerTest() == nullptr);
    QVERIFY(!m_doc->programmer()->padRun()->isTesting());
    // Another tab ends it too.
    boards->testButton(rowFirst)->click();
    QVERIFY(win->controllerTest() != nullptr);
    win->showTab(ControlSurfacesWindow::ControlMapTab);
    QVERIFY(win->controllerTest() == nullptr);
    QVERIFY(!m_doc->programmer()->padRun()->isTesting());

    // Unplugged, a pad this computer keeps jobs for is still listed, its jobs settable.
    stub->m_connectionInfo.clear();
    boards->refresh();
    int away = -1;
    for (int i = 0; i < boards->rowCount(); ++i)
        if (boards->board(i).pad && boards->board(i).identity == second)
            away = i;
    QVERIFY(away >= 0);
    QVERIFY(!boards->board(away).plugged);
    QVERIFY(boards->testButton(away) == nullptr);
    QVERIFY(!boards->jobSwitch(away, ControllerJobs::RunCues)->isChecked());
    boards->jobSwitch(away, ControllerJobs::RunCues)->click();
    QCOMPARE(jobs->jobsOf(second), ControllerJobs::Jobs(ControllerJobs::AllJobs));
}

/* Control ▸ Control Surfaces…: the DualSense line that says what one does
   (none here) gives way to the pad when one is connected, and the pick goes
   with it; its drawing follows the jobs it is given. */
void ConnectionsTree_Test::aConnectedPadTakesItsKindsLine()
{
    IOPluginStub *stub = stubOf(m_doc);
    ControllerJobs *jobs = m_doc->programmer()->controllerJobs();
    QPointer<ControlSurfacesWindow> win;
    auto restore = qScopeGuard([stub, jobs, &win]() {
        stub->m_connectionInfo.clear();
        stub->m_lineDeviceKind.clear();
        jobs->resetAll();
        if (win != nullptr)
            win->close();
        QApplication::processEvents();
    });
    jobs->resetAll();
    stub->m_linesAreHardware = true;
    stub->m_lineNames = QStringList() << QStringLiteral("DualSense Wireless Controller");
    win = ControlSurfacesWindow::open(m_doc, nullptr, ControlSurfacesWindow::BoardsTab);
    ControlSurfaceBoards *boards = win->boards();
    int kinds = 0, sense = -1;
    for (int i = 0; i < boards->listedCount(); ++i)
        if (boards->board(i).kindOnly)
        {
            ++kinds;
            if (boards->board(i).kind == QLatin1String("dualsense"))
                sense = i;
        }
    QCOMPARE(kinds, 3);
    QVERIFY(sense >= boards->rowCount());
    boards->setCurrentRow(sense);
    QVERIFY(boards->connectButton(sense) != nullptr);

    // Connected: its own line, picked, and no line of its kind beside it.
    stub->m_connectionInfo = { { 0, QStringLiteral("Bluetooth") } };
    stub->m_lineDeviceKind = { { 0, QStringLiteral("dualsense") } };
    boards->refresh();
    const int row = boards->currentRow();
    QVERIFY(row >= 0 && row < boards->rowCount());
    QVERIFY(boards->board(row).pad && boards->board(row).plugged && !boards->board(row).kindOnly);
    kinds = 0;
    for (int i = 0; i < boards->listedCount(); ++i)
        kinds += boards->board(i).kindOnly ? 1 : 0;
    QCOMPARE(kinds, 2);
    QCOMPARE(boards->sectionItem(ControlSurfaceBoards::Controllers)->text(0), QStringLiteral("Game Controllers (1)"));
    QVERIFY(boards->connectButton(row) == nullptr);
    QVERIFY(boards->testButton(row) != nullptr);

    // Its drawing says what it does with the jobs it has.
    FocusControlMap *map = boards->padPicture(row);
    QVERIFY(map != nullptr && map->isVisibleTo(win));
    QCOMPARE(map->family(), PadNames::DualSense);
    QCOMPARE(map->roleNote(GamepadRole::A), QStringLiteral("GO or hit H1"));
    QCOMPARE(map->roleNote(GamepadRole::LeftX), QStringLiteral("Follow spot"));
    boards->jobSwitch(row, ControllerJobs::RunCues)->click();
    QCOMPARE(map->roleNote(GamepadRole::A), QString());
    QCOMPARE(map->roleNote(GamepadRole::LeftX), QStringLiteral("Follow spot"));
    // One picture at a time: the test has its own.
    boards->testButton(row)->click();
    QVERIFY(win->controllerTest() != nullptr);
    QVERIFY(!map->isVisibleTo(win));
    boards->testButton(row)->click();
    QVERIFY(map->isVisibleTo(win));
}

void ConnectionsTree_Test::targetAliasIsShownOnTheRow()
{
    IOPluginStub *stub = stubOf(m_doc);
    stub->m_devices << makeDevice(0, "CR041R", "172.18.2.10");
    m_doc->inputOutputMap()->setTargetAlias("172.18.2.10", "Stage left rack");

    ConnectionsTree tree(m_doc);
    tree.refresh();

    QTreeWidgetItem *dev = itemWithAddress(tree.m_tree, "172.18.2.10");
    QVERIFY(dev != NULL);
    // The operator's name beats the node's own, and the address stays put.
    QCOMPARE(dev->text(COL_NAME), QString("Stage left rack (172.18.2.10)"));
}

/****************************************************************************
 * Default expansion and its memory
 ****************************************************************************/

void ConnectionsTree_Test::defaultExpansionStopsBelowTheInterface()
{
    IOPluginStub *stub = stubOf(m_doc);
    QLCIOPlugin::Device d = makeDevice(0, "CR041R", "172.18.2.10");
    d.portLabels << "0:0:0" << "0:0:1";
    d.portUniverses << 0x000 << 0x001;
    stub->m_devices << d;

    ConnectionsTree tree(m_doc);   // the constructor's refresh applies defaults

    QList<QTreeWidgetItem *> plugins = itemsOfKind(tree.m_tree, KIND_PLUGIN);
    QList<QTreeWidgetItem *> lines = itemsOfKind(tree.m_tree, KIND_LINE);
    QVERIFY(plugins.isEmpty() == false);
    QVERIFY(lines.isEmpty() == false);

    // Protocol and interface open: that is the shape of the rig on one screen.
    QVERIFY(plugins.at(0)->isExpanded() == true);
    QVERIFY(lines.at(0)->isExpanded() == true);

    // The device and everything under it closed: a real show expands to
    // hundreds of port and universe rows, and arriving at a wall of leaves
    // means closing your way back out to find the question you came in with.
    QTreeWidgetItem *dev = itemWithAddress(tree.m_tree, "172.18.2.10");
    QVERIFY(dev != NULL);
    QVERIFY(dev->childCount() > 0);
    QVERIFY(dev->isExpanded() == false);
}

void ConnectionsTree_Test::operatorExpansionSurvivesRebuild()
{
    IOPluginStub *stub = stubOf(m_doc);
    QLCIOPlugin::Device d = makeDevice(0, "CR041R", "172.18.2.10");
    d.portLabels << "0:0:0" << "0:0:1";
    d.portUniverses << 0x000 << 0x001;
    stub->m_devices << d;

    ConnectionsTree tree(m_doc);

    QTreeWidgetItem *dev = itemWithAddress(tree.m_tree, "172.18.2.10");
    QVERIFY(dev != NULL);
    QVERIFY(dev->isExpanded() == false);

    dev->setExpanded(true);
    tree.refresh();     // the five-second rebuild must not fight the operator

    dev = itemWithAddress(tree.m_tree, "172.18.2.10");
    QVERIFY(dev != NULL);
    QVERIFY2(dev->isExpanded() == true,
             "a branch the operator opened reclosed itself on the next rebuild");

    // And closing it again sticks, which the old collapse-only memory could
    // not express once the default stopped being "everything open".
    dev->setExpanded(false);
    tree.refresh();
    dev = itemWithAddress(tree.m_tree, "172.18.2.10");
    QVERIFY(dev != NULL);
    QVERIFY(dev->isExpanded() == false);
}

/****************************************************************************
 * The "still searching" banner
 ****************************************************************************/

void ConnectionsTree_Test::bannerHidesOnceSomethingIsHeard()
{
    IOPluginStub *stub = stubOf(m_doc);

    {
        // Nothing heard and barely any time passed: the tree is genuinely
        // incomplete and saying "nothing is connected" would be wrong.
        ConnectionsTree empty(m_doc);
        empty.show();
        QVERIFY(empty.m_status->isVisibleTo(&empty) == true);
    }

    stub->m_devices << makeDevice(0, "CR041R", "172.18.2.10");

    ConnectionsTree found(m_doc);
    found.show();
    found.refresh();

    // Searching ends when something is found, not when a stopwatch says so.
    // Keeping the banner up for a fixed six seconds after devices are already
    // listed made a finished tree look unfinished.
    QVERIFY(found.m_status->isVisibleTo(&found) == false);
}

/****************************************************************************
 * Repointing an existing patch
 ****************************************************************************/

void ConnectionsTree_Test::retargetWritesTargetOntoTheExistingPatch()
{
    IOPluginStub *stub = stubOf(m_doc);
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setOutputPatch(0, stub->name(), "", 0, false, 0) == true);

    ConnectionsTree tree(m_doc);

    // applyTarget is the single writer both the create and the edit path go
    // through, so a patch made by one and changed by the other cannot end up
    // describing itself two different ways.
    QVERIFY(tree.applyTarget(0, stub->name(), 0, "172.18.2.10", 0x011) == true);

    QString addr;
    quint32 port = 0;
    QVERIFY(tree.patchTarget(0, stub->name(), 0, addr, port) == true);
    QCOMPARE(addr, QString("172.18.2.10"));
    QCOMPARE(port, quint32(0x011));

    // Repointing overwrites in place rather than adding a second patch: a node
    // swapped for a spare must not cost the patch and everything under it.
    QVERIFY(tree.applyTarget(0, stub->name(), 0, "172.18.2.11", 0x022) == true);
    QCOMPARE(iom->outputPatchesCount(0), 1);
    QVERIFY(tree.patchTarget(0, stub->name(), 0, addr, port) == true);
    QCOMPARE(addr, QString("172.18.2.11"));
    QCOMPARE(port, quint32(0x022));

    // A line the universe is not patched to is not silently created.
    QVERIFY(tree.applyTarget(0, stub->name(), 3, "10.0.0.1", 0) == false);
}

void ConnectionsTree_Test::retargetToBroadcastRemovesTheParameters()
{
    IOPluginStub *stub = stubOf(m_doc);
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setOutputPatch(0, stub->name(), "", 0, false, 0) == true);

    ConnectionsTree tree(m_doc);
    QVERIFY(tree.applyTarget(0, stub->name(), 0, "172.18.2.10", 0x011) == true);

    OutputPatch *op = iom->universe(0)->outputPatch(0);
    QVERIFY(op != NULL);
    QVERIFY(op->getPluginParameters().contains("outputIP"));

    // Broadcast is an ABSENT parameter, not an empty one: absent means the
    // plugin's own default, empty means a configured destination of nowhere.
    op->unSetPluginParameter("outputIP");
    op->unSetPluginParameter("outputUni");
    QVERIFY(op->getPluginParameters().contains("outputIP") == false);

    QString addr;
    quint32 port = 0;
    QVERIFY(tree.patchTarget(0, stub->name(), 0, addr, port) == false);
}

/****************************************************************************
 * Plugin parameters
 ****************************************************************************/

void ConnectionsTree_Test::patchParameterDistinguishesAbsentFromZero()
{
    IOPluginStub *stub = stubOf(m_doc);
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setOutputPatch(0, stub->name(), "", 0, false, 0) == true);

    ConnectionsTree tree(m_doc);

    // Absent is not zero. "midichannel 0" means channel 1 (16: every one) and "mode
    // unset" means the plugin's default -- a reader that cannot tell the
    // difference shows a value the rig is not actually using, and a menu
    // built from it puts a checkmark on the wrong row.
    QVERIFY(tree.patchParameter(0, stub->name(), 0, true, "mode").isValid() == false);

    tree.setPatchParameter(0, stub->name(), 0, true, "mode", QString("Note Velocity"));
    const QVariant v = tree.patchParameter(0, stub->name(), 0, true, "mode");
    QVERIFY(v.isValid());
    QCOMPARE(v.toString(), QString("Note Velocity"));

    // A line this universe is not patched to has no parameters to report.
    QVERIFY(tree.patchParameter(0, stub->name(), 2, true, "mode").isValid() == false);
}

void ConnectionsTree_Test::setPatchParameterWritesOutputAndInputPatches()
{
    IOPluginStub *stub = stubOf(m_doc);
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setOutputPatch(0, stub->name(), "", 0, false, 0) == true);
    QVERIFY(iom->setInputPatch(0, stub->name(), "", 1) == true);

    ConnectionsTree tree(m_doc);

    // Output and input patches are separate objects under one universe, and a
    // parameter written to the wrong one is silently lost.
    tree.setPatchParameter(0, stub->name(), 1, false, "midichannel", 5);
    QCOMPARE(tree.patchParameter(0, stub->name(), 1, false, "midichannel").toInt(), 5);
    QVERIFY(tree.patchParameter(0, stub->name(), 0, true, "midichannel").isValid() == false);

    tree.setPatchParameter(0, stub->name(), 0, true, "transmitMode", QString("Full"));
    QCOMPARE(tree.patchParameter(0, stub->name(), 0, true, "transmitMode").toString(),
             QString("Full"));
    QVERIFY(tree.patchParameter(0, stub->name(), 1, false, "transmitMode").isValid() == false);
}

/****************************************************************************
 * Bulk retarget
 ****************************************************************************/

void ConnectionsTree_Test::selectedUniversesRejectsAMixedPluginSelection()
{
    IOPluginStub *stub = stubOf(m_doc);
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setOutputPatch(0, stub->name(), "", 0, false, 0) == true);
    QVERIFY(iom->setOutputPatch(1, stub->name(), "", 1, false, 0) == true);

    ConnectionsTree tree(m_doc);
    tree.refresh();

    QList<QTreeWidgetItem *> unis;
    foreach (QTreeWidgetItem *it, allItems(tree.m_tree))
    {
        if (it->data(COL_NAME, ROLE_UNIVERSE).isValid()
                && it->data(COL_NAME, ROLE_OUTPUT).toBool())
            unis << it;
    }
    QVERIFY(unis.count() >= 2);

    foreach (QTreeWidgetItem *it, unis)
        it->setSelected(true);

    QString plug;
    QList<quint32> lines;
    QCOMPARE(tree.selectedUniverses(plug, lines).count(), unis.count());
    QCOMPARE(plug, stub->name());

    // Two protocols in one selection have no single meaning for "aim these at
    // a node" -- refusing beats guessing which half was meant.
    unis.at(0)->setData(COL_NAME, ROLE_PLUGIN, QString("Some Other Protocol"));
    QVERIFY(tree.selectedUniverses(plug, lines).isEmpty());
    QVERIFY(plug.isEmpty());
}

/* The five-second rebuild dropped the selection and scrolled back to the top:
   the universe you had just clicked was gone and the list jumped. */
void ConnectionsTree_Test::aRefreshKeepsTheSelectionAndThePlace()
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    for (int i = 0; i < 40; ++i)
        QVERIFY(iom->addUniverse());
    ConnectionsTree tree(m_doc);
    tree.resize(900, 300);                       // short: the list scrolls
    tree.show();
    tree.refresh();
    tree.m_tree->expandAll();
    QApplication::processEvents();

    QTreeWidgetItem *row = nullptr;
    foreach (QTreeWidgetItem *it, allItems(tree.m_tree))
        if (it->data(COL_NAME, ROLE_UNIVERSE).isValid() && it->data(COL_NAME, ROLE_UNIVERSE).toUInt() == 30)
            row = it;
    QVERIFY(row != nullptr);
    tree.m_tree->setCurrentItem(row);
    QVERIFY(tree.m_tree->verticalScrollBar()->maximum() > 0);
    const int scroll = tree.m_tree->verticalScrollBar()->value();
    QVERIFY(scroll > 0);                         // scrolled down to it

    tree.refresh();
    QApplication::processEvents();
    QTreeWidgetItem *cur = tree.m_tree->currentItem();
    QVERIFY(cur != nullptr);
    QCOMPARE(cur->data(COL_NAME, ROLE_UNIVERSE).toUInt(), quint32(30));
    QVERIFY(cur->isSelected());
    QCOMPARE(tree.m_tree->selectedItems().size(), 1);
    QCOMPARE(tree.m_tree->verticalScrollBar()->value(), scroll);
    QCOMPARE(tree.m_output->universe(), quint32(30));   // still showing it
}

/* A right-click menu holds the row it opened on; a rebuild under it tore that
   row down, so Patch... acted on nothing. */
void ConnectionsTree_Test::noRefreshUnderAnOpenMenu()
{
    ConnectionsTree tree(m_doc);
    tree.resize(900, 500);
    tree.show();
    tree.refresh();
    QVERIFY(tree.m_tree->topLevelItemCount() > 0);
    QTreeWidgetItem *first = tree.m_tree->topLevelItem(0);

    QMenu menu;
    menu.addAction("Patch...");
    menu.popup(tree.mapToGlobal(QPoint(10, 10)));
    QTRY_VERIFY(QApplication::activePopupWidget() != nullptr);
    tree.refresh();
    QCOMPARE(tree.m_tree->topLevelItem(0), first);      // not rebuilt
    menu.close();
    QTRY_VERIFY(QApplication::activePopupWidget() == nullptr);
    tree.refresh();
    QVERIFY(tree.m_tree->topLevelItemCount() > 0);
}

void ConnectionsTree_Test::onlyTheNameIsEditedAndASelectedUniverseShowsWhatItSends()
{
    IOPluginStub *stub = stubOf(m_doc);
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setOutputPatch(1, stub->name(), "", 1, false, 0) == true);
    Fixture *fx = new Fixture(m_doc);
    fx->setName("Front Par");
    fx->setUniverse(1);
    fx->setAddress(10);
    fx->setChannels(3);
    QVERIFY(m_doc->addFixture(fx));

    ConnectionsTree tree(m_doc);
    tree.resize(1200, 700);
    tree.show();
    tree.refresh();
    QTreeWidgetItem *row = nullptr;
    foreach (QTreeWidgetItem *it, allItems(tree.m_tree))
        if (it->data(COL_NAME, ROLE_UNIVERSE).isValid() && it->data(COL_NAME, ROLE_UNIVERSE).toUInt() == 1
            && it->data(COL_NAME, ROLE_OUTPUT).toBool())
            row = it;
    QVERIFY(row != nullptr);

    // "clicking to edit the text should only work on the device .. not on
    // detail or carries"
    auto editors = [&tree]() {
        QApplication::processEvents();
        return tree.m_tree->viewport()->findChildren<QLineEdit *>().size();
    };
    tree.m_tree->editItem(row, COL_DETAIL);
    QCOMPARE(editors(), 0);
    tree.m_tree->editItem(row, COL_CARRIES);
    QCOMPARE(editors(), 0);
    if (row->flags() & Qt::ItemIsEditable)
    {
        tree.m_tree->editItem(row, COL_NAME);
        QCOMPARE(editors(), 1);
        tree.m_tree->closePersistentEditor(row, COL_NAME);
        QApplication::processEvents();
    }

    // Selected, its output is shown on the right: what it sends, as it sends it.
    QCOMPARE(tree.m_output->universe(), Universe::invalid());
    tree.m_tree->setCurrentItem(row);
    QCOMPARE(tree.m_output->universe(), quint32(1));
    QByteArray out(16, char(0));
    out[10] = char(200);
    out[12] = char(17);
    emit iom->universeWritten(1, out);
    emit iom->universeWritten(2, QByteArray(16, char(99)));     // another universe: not this one
    QCOMPARE(int(uchar(tree.m_output->values().at(10))), 200);
    QCOMPARE(int(uchar(tree.m_output->values().at(12))), 17);
    QCOMPARE(int(uchar(tree.m_output->values().at(0))), 0);
    QCOMPARE(tree.m_output->values().size(), 512);
    // Drawn without trouble, a fixture's span named.
    QVERIFY(!tree.m_output->grab().isNull());
}

void ConnectionsTree_Test::selectedUniversesDeduplicatesFannedOutUniverses()
{
    IOPluginStub *stub = stubOf(m_doc);
    InputOutputMap *iom = m_doc->inputOutputMap();
    // One universe, two output legs -- so it occupies two rows.
    QVERIFY(iom->setOutputPatch(0, stub->name(), "", 0, false, 0) == true);
    QVERIFY(iom->setOutputPatch(0, stub->name(), "", 1, false, 1) == true);

    ConnectionsTree tree(m_doc);
    tree.refresh();

    int rows = 0;
    foreach (QTreeWidgetItem *it, allItems(tree.m_tree))
    {
        if (it->data(COL_NAME, ROLE_UNIVERSE).isValid()
                && it->data(COL_NAME, ROLE_UNIVERSE).toUInt() == 0
                && it->data(COL_NAME, ROLE_OUTPUT).toBool())
        {
            it->setSelected(true);
            rows++;
        }
    }
    QVERIFY2(rows >= 2, "a fanned-out universe should occupy several rows");

    // Selecting both legs is still one universe. Counting it twice would make
    // the auto-increment skip a port for every extra leg.
    QString plug;
    QList<quint32> lines;
    QCOMPARE(tree.selectedUniverses(plug, lines).count(), 1);
    QCOMPARE(lines.count(), 1);
}

/* Two universes pointed at the same node AND port both write it every tick, so
   the fixture shows whichever arrived last: a patch that reads as correct on
   every screen and is wrong on the floor. Nothing stopped it.

   The rule is keyed on the destination, not the plugin line -- for Art-Net a
   line is a network interface and sharing one is normal, which is what the
   first half of this test pins down. */
void ConnectionsTree_Test::twoUniversesCannotTargetTheSameNodePort()
{
    IOPluginStub *stub = stubOf(m_doc);
    InputOutputMap *iom = m_doc->inputOutputMap();
    for (quint32 u = 0; u < 3; u++)
        QVERIFY(iom->setOutputPatch(u, stub->name(), "", 0, false, 0) == true);

    ConnectionsTree tree(m_doc);

    // Universe 0 takes 172.18.2.10 port 0x011.
    QVERIFY(tree.applyTarget(0, stub->name(), 0, "172.18.2.10", 0x011) == true);

    // Same NIC, DIFFERENT port: ordinary Art-Net, and it must keep working.
    QVERIFY(tree.applyTarget(1, stub->name(), 0, "172.18.2.10", 0x012) == true);

    // Same NIC, same node, SAME port: refused.
    QVERIFY(tree.applyTarget(2, stub->name(), 0, "172.18.2.10", 0x011) == false);

    // ...and the refusal left universe 2 alone rather than half-applying it.
    QString a;
    quint32 p = 0;
    if (tree.patchTarget(2, stub->name(), 0, a, p) == true)
        QVERIFY2(!(a == QString("172.18.2.10") && p == 0x011),
                 "the refused target was written anyway");

    // A different NODE on the same port address is a different destination.
    QVERIFY(tree.applyTarget(2, stub->name(), 0, "172.18.2.99", 0x011) == true);

    // Re-applying a universe's OWN target is not a self-collision.
    QVERIFY(tree.applyTarget(0, stub->name(), 0, "172.18.2.10", 0x011) == true);

    // And the owner is reported for the message the UI shows.
    QCOMPARE(tree.universeOnTarget(stub->name(), 0, "172.18.2.10", 0x011, 2), quint32(0));
}

void ConnectionsTree_Test::bulkRetargetNumbersPortsUpwardAndIsOneUndoStep()
{
    IOPluginStub *stub = stubOf(m_doc);
    InputOutputMap *iom = m_doc->inputOutputMap();
    for (quint32 u = 0; u < 3; u++)
        QVERIFY(iom->setOutputPatch(u, stub->name(), "", 0, false, 0) == true);

    ConnectionsTree tree(m_doc);

    // Drive applyTarget the way retargetSelection does, so the numbering rule
    // is under test without a modal dialog in the way.
    const QList<quint32> unis = QList<quint32>() << 0 << 1 << 2;
    iom->patchUndo()->capture(unis, "retarget 3 universes");

    const quint32 first = 0x011;    // 0:1:1
    for (int i = 0; i < unis.count(); i++)
        QVERIFY(tree.applyTarget(unis.at(i), stub->name(), 0, "172.18.2.10",
                                 first + quint32(i)) == true);

    for (int i = 0; i < unis.count(); i++)
    {
        QString a;
        quint32 p = 0;
        QVERIFY(tree.patchTarget(unis.at(i), stub->name(), 0, a, p) == true);
        QCOMPARE(a, QString("172.18.2.10"));
        QCOMPARE(p, first + quint32(i));
    }

    // One step for the whole set: a wrong node address costs one press, not
    // three corrections. That is the condition the feature is worth having on.
    QVERIFY(iom->patchUndo()->canUndo() == true);
    QVERIFY(iom->patchUndo()->undo() == true);
    for (int i = 0; i < unis.count(); i++)
    {
        QString a;
        quint32 p = 0;
        QVERIFY2(tree.patchTarget(unis.at(i), stub->name(), 0, a, p) == false,
                 "undo left a target behind on one of the universes");
    }
    QVERIFY(iom->patchUndo()->canUndo() == false);
}

/****************************************************************************
 * Multi-universe patch / unpatch
 ****************************************************************************/

/** The By-universe list, every universe showing, on screen so it can be
    clicked. */
static void showUniverseList(ConnectionsTree &tree)
{
    tree.resize(1000, 600);
    tree.m_showUnused->setChecked(true);
    tree.m_byUniverse->setChecked(true);
    tree.show();
    tree.refresh();
    QApplication::processEvents();
}

static QTreeWidgetItem *universeRow(QTreeWidget *tree, quint32 id)
{
    foreach (QTreeWidgetItem *it, allItems(tree))
        if (it->data(COL_NAME, ROLE_UNIVERSE).isValid()
                && it->data(COL_NAME, ROLE_UNIVERSE).toUInt() == id)
            return it;
    return NULL;
}

/** Click a universe's row the way a hand does, with @p mod held. */
static void clickUniverse(ConnectionsTree &tree, quint32 id,
                          Qt::KeyboardModifiers mod = Qt::NoModifier)
{
    QTreeWidgetItem *row = universeRow(tree.m_tree, id);
    QVERIFY(row != NULL);
    /* On its name: the patch columns make a row wider than the list. */
    const QPoint at = tree.m_tree->visualRect(tree.m_tree->indexFromItem(row, COL_NAME)).center();
    QTest::mouseClick(tree.m_tree->viewport(), Qt::LeftButton, mod, at);
    QApplication::processEvents();
}

/** Pick @p pick (by prefix) from the context menu opened on @p row. */
static QStringList contextMenuOnItem(ConnectionsTree &tree, QTreeWidgetItem *row, const QString &pick,
                                     const std::function<void()> &whileOpen = std::function<void()>(),
                                     const QString &shot = QString())
{
    QStringList seen;
    if (row == NULL)
        return seen;
    QTimer::singleShot(0, [&seen, pick, whileOpen, shot]() {
        QMenu *m = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        if (m == NULL)
            return;
        const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
        if (shot.isEmpty() == false && dir.isEmpty() == false)
        {
            QDir().mkpath(dir);
            m->grab().save(QString("%1/%2.png").arg(dir, shot));
        }
        // What may happen while it is open (the kept-patch retry's timer).
        if (whileOpen)
            whileOpen();
        QAction *chosen = NULL;
        foreach (QAction *a, m->actions())
        {
            seen << a->text();
            if (chosen == NULL && pick.isEmpty() == false && a->text().startsWith(pick))
                chosen = a;
        }
        if (chosen != NULL)
        {
            m->setActiveAction(chosen);
            QTest::keyClick(m, Qt::Key_Return);
        }
        else
            m->close();
    });
    tree.m_tree->scrollToItem(row);
    tree.slotContextMenu(tree.m_tree->visualItemRect(row).center());
    QApplication::processEvents();
    return seen;
}

/** Click @p row on its name, as a hand does. */
static void clickItem(ConnectionsTree &tree, QTreeWidgetItem *row)
{
    QVERIFY(row != NULL);
    tree.m_tree->scrollToItem(row);
    const QPoint at = tree.m_tree->visualRect(tree.m_tree->indexFromItem(row, COL_NAME)).center();
    QTest::mouseClick(tree.m_tree->viewport(), Qt::LeftButton, Qt::NoModifier, at);
    QApplication::processEvents();
}

/** Pick @p text (by prefix) from the context menu opened on @p id's row. */
static QStringList contextMenuOn(ConnectionsTree &tree, quint32 id, const QString &pick)
{
    QStringList seen;
    QTimer::singleShot(0, [&seen, pick]() {
        QMenu *m = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        if (m == NULL)
            return;
        QAction *chosen = NULL;
        foreach (QAction *a, m->actions())
        {
            seen << a->text();
            if (chosen == NULL && pick.isEmpty() == false && a->text().startsWith(pick))
                chosen = a;
        }
        if (chosen != NULL)
        {
            m->setActiveAction(chosen);
            QTest::keyClick(m, Qt::Key_Return);
        }
        else
            m->close();
    });
    QTreeWidgetItem *row = universeRow(tree.m_tree, id);
    tree.slotContextMenu(tree.m_tree->visualItemRect(row).center());
    QApplication::processEvents();
    return seen;
}

static IOPluginStub *fourPortNode(Doc *doc)
{
    IOPluginStub *stub = stubOf(doc);
    stub->m_supportsTargets = true;
    QLCIOPlugin::Device node = makeDevice(0, "Quad", "172.18.2.50");
    for (quint32 p = 0; p < 4; p++)
    {
        node.portLabels << QString("0:0:%1").arg(p);
        node.portUniverses << p;
    }
    stub->m_devices << node;
    InputOutputMap *iom = doc->inputOutputMap();
    while (iom->universesCount() < 8)
        iom->addUniverse();
    return stub;
}

void ConnectionsTree_Test::selectionRemembersTheOrderUniversesWerePicked()
{
    fourPortNode(m_doc);
    ConnectionsTree tree(m_doc);
    showUniverseList(tree);

    // Listed 1..8; picked 3, then 1, 4, 2. A selection model can only ever
    // say "1, 2, 3, 4" -- the order is what has to be remembered.
    clickUniverse(tree, 2);
    clickUniverse(tree, 0, Qt::ControlModifier);
    clickUniverse(tree, 3, Qt::ControlModifier);
    clickUniverse(tree, 1, Qt::ControlModifier);
    QCOMPARE(tree.orderedSelectedUniverses(), QList<quint32>() << 2 << 0 << 3 << 1);

    // The five-second rebuild clears and restores the selection: not a
    // reason to forget the order.
    tree.refresh();
    QApplication::processEvents();
    QCOMPARE(tree.orderedSelectedUniverses(), QList<quint32>() << 2 << 0 << 3 << 1);

    // Ctrl-clicking one off drops just that one.
    clickUniverse(tree, 0, Qt::ControlModifier);
    QCOMPARE(tree.orderedSelectedUniverses(), QList<quint32>() << 2 << 3 << 1);

    // A plain click starts again; a shift-click range adds in list order.
    clickUniverse(tree, 6);
    clickUniverse(tree, 4, Qt::ShiftModifier);
    QCOMPARE(tree.orderedSelectedUniverses(), QList<quint32>() << 6 << 4 << 5);
}

void ConnectionsTree_Test::multiPatchPutsThemOnTheDevicePortsInPickedOrder()
{
    IOPluginStub *stub = fourPortNode(m_doc);
    InputOutputMap *iom = m_doc->inputOutputMap();
    // An unselected universe, patched elsewhere: must not move.
    QVERIFY(iom->setOutputPatch(7, stub->name(), "", 1, false, 0));

    ConnectionsTree tree(m_doc);
    showUniverseList(tree);

    // Five picked for a four-port node, out of list order: 3, 1, 4, 2, 6.
    clickUniverse(tree, 2);
    clickUniverse(tree, 0, Qt::ControlModifier);
    clickUniverse(tree, 3, Qt::ControlModifier);
    clickUniverse(tree, 1, Qt::ControlModifier);
    clickUniverse(tree, 5, Qt::ControlModifier);
    const QList<quint32> picked = tree.orderedSelectedUniverses();
    QCOMPARE(picked, QList<quint32>() << 2 << 0 << 3 << 1 << 5);

    // The menu now offers it for the whole selection, by count.
    const QStringList offered = contextMenuOn(tree, 0, QString());
    QVERIFY2(offered.contains("Patch 5 Selected Universes to…"), qPrintable(offered.join(" | ")));

    const QList<quint32> ports = QList<quint32>() << 0 << 1 << 2 << 3;
    const ConnectionsTree::OrderedPatch plan = tree.planOrderedPatch(
        picked, stub->name(), 0, "172.18.2.50", ports, QStringList(), false);
    QCOMPARE(plan.entries.count(), 4);
    QCOMPARE(plan.overflow, QList<quint32>() << 5);   // said, not wrapped or dropped
    QVERIFY(plan.conflicts.isEmpty());

    int rebuilds = 0;
    // Its own context, gone before rebuilds is: tree's teardown resets the
    // model again after this frame's locals are out of scope.
    QObject counting;
    connect(tree.m_tree->model(), &QAbstractItemModel::modelReset, &counting, [&rebuilds]() { rebuilds++; });
    QCOMPARE(tree.applyOrderedPatch(plan), 4);
    QCOMPARE(rebuilds, 1);                             // one rebuild, not one per universe

    // Port k carries the k-th one PICKED.
    for (int k = 0; k < 4; k++)
    {
        QString a;
        quint32 p = 99;
        QVERIFY(tree.patchTarget(picked.at(k), stub->name(), 0, a, p));
        QCOMPARE(a, QString("172.18.2.50"));
        QCOMPARE(p, quint32(k));
    }
    // The one that did not fit, and the one not selected, are as they were.
    QCOMPARE(iom->outputPatchesCount(5), 0);
    QCOMPARE(iom->outputPatchesCount(7), 1);
    QCOMPARE(iom->outputPatch(7)->output(), quint32(1));

    // Re-ordering the same four across the same four ports is not a clash
    // with themselves.
    const QList<quint32> reversed = QList<quint32>() << 1 << 3 << 0 << 2;
    const ConnectionsTree::OrderedPatch again = tree.planOrderedPatch(
        reversed, stub->name(), 0, "172.18.2.50", ports, QStringList(), false);
    QVERIFY(again.conflicts.isEmpty());
    QCOMPARE(tree.applyOrderedPatch(again), 4);
    for (int k = 0; k < 4; k++)
    {
        QString a;
        quint32 p = 99;
        QVERIFY(tree.patchTarget(reversed.at(k), stub->name(), 0, a, p));
        QCOMPARE(p, quint32(k));
    }

    // One undo step for the whole set.
    QVERIFY(iom->patchUndo()->undo());
    for (int k = 0; k < 4; k++)
    {
        QString a;
        quint32 p = 99;
        QVERIFY(tree.patchTarget(picked.at(k), stub->name(), 0, a, p));
        QCOMPARE(p, quint32(k));
    }
}

void ConnectionsTree_Test::multiPatchSkipsAPortAnotherUniverseHolds()
{
    IOPluginStub *stub = fourPortNode(m_doc);
    InputOutputMap *iom = m_doc->inputOutputMap();
    ConnectionsTree tree(m_doc);
    // Universe 8 already sends to the node's port 3.
    QVERIFY(iom->setOutputPatch(7, stub->name(), "", 0, false, 0));
    QVERIFY(tree.applyTarget(7, stub->name(), 0, "172.18.2.50", 2));

    const QList<quint32> picked = QList<quint32>() << 3 << 2 << 1 << 0;
    const ConnectionsTree::OrderedPatch plan = tree.planOrderedPatch(
        picked, stub->name(), 0, "172.18.2.50",
        QList<quint32>() << 0 << 1 << 2 << 3, QStringList(), false);

    // The third one picked would land on universe 8's port: skipped, and who
    // holds it is said. The rest keep their positions -- port k is still
    // the k-th pick, nothing shuffles up into the gap.
    QCOMPARE(plan.conflicts.count(), 1);
    QCOMPARE(plan.conflicts.first().universe, quint32(1));
    QCOMPARE(plan.conflicts.first().owner, quint32(7));
    QCOMPARE(tree.applyOrderedPatch(plan), 3);
    QCOMPARE(iom->outputPatchesCount(1), 0);
    QString a;
    quint32 p = 99;
    QVERIFY(tree.patchTarget(0, stub->name(), 0, a, p));
    QCOMPARE(p, quint32(3));
    QVERIFY(tree.patchTarget(7, stub->name(), 0, a, p));
    QCOMPARE(p, quint32(2));                           // untouched
}

void ConnectionsTree_Test::multiUnpatchRemovesEveryOneInOneStep()
{
    IOPluginStub *stub = fourPortNode(m_doc);
    InputOutputMap *iom = m_doc->inputOutputMap();
    for (quint32 u = 0; u < 5; u++)
        QVERIFY(iom->setOutputPatch(u, stub->name(), "", u % 4, false, 0));

    ConnectionsTree tree(m_doc);
    showUniverseList(tree);
    clickUniverse(tree, 3);
    clickUniverse(tree, 0, Qt::ControlModifier);
    clickUniverse(tree, 2, Qt::ControlModifier);
    clickUniverse(tree, 1, Qt::ControlModifier);

    int rebuilds = 0;
    // Its own context, gone before rebuilds is: tree's teardown resets the
    // model again after this frame's locals are out of scope.
    QObject counting;
    connect(tree.m_tree->model(), &QAbstractItemModel::modelReset, &counting, [&rebuilds]() { rebuilds++; });

    // From the menu, as Branson would: all four go at once.
    const QStringList offered = contextMenuOn(tree, 1, "Unpatch 4 Selected Universes");
    QVERIFY2(offered.contains("Unpatch 4 Selected Universes"), qPrintable(offered.join(" | ")));
    // ...and the single-row action is still there for the row under the pointer.
    QVERIFY(offered.contains("Unpatch from This Interface"));

    for (quint32 u = 0; u < 4; u++)
        QCOMPARE(iom->outputPatchesCount(u), 0);
    QCOMPARE(iom->outputPatchesCount(4), 1);           // not selected: kept
    QCOMPARE(rebuilds, 1);

    // One press of Undo Patch Change puts all four back.
    QVERIFY(iom->patchUndo()->canUndo());
    QVERIFY(iom->patchUndo()->undo());
    for (quint32 u = 0; u < 4; u++)
    {
        QCOMPARE(iom->outputPatchesCount(u), 1);
        QCOMPARE(iom->outputPatch(u)->output(), u % 4);
    }
}

/****************************************************************************
 * Reachability probing
 ****************************************************************************/

void ConnectionsTree_Test::rescanProbesUnheardTargetsOnly()
{
    IOPluginStub *stub = stubOf(m_doc);
    InputOutputMap *iom = m_doc->inputOutputMap();

    // One target we have heard from, one we have only been told about.
    stub->m_devices << makeDevice(0, "CR041R", "172.18.2.10");
    iom->addManualTarget(stub->name(), 0, "172.18.2.99");

    ConnectionsTree tree(m_doc);
    stub->m_probed.clear();
    tree.slotRescan();

    // The silent one is asked directly -- otherwise its amber tint means "no
    // question asked" rather than "no answer".
    QVERIFY2(stub->m_probed.contains("172.18.2.99"),
             "a hand-declared target that has never answered was not probed");

    // The one already answering broadcasts is not: it needs no unicast, and
    // probing every known node would multiply the traffic this keeps low.
    QVERIFY2(stub->m_probed.contains("172.18.2.10") == false,
             "a node already heard from should not be probed as well");
}

void ConnectionsTree_Test::rescanProbesAddressesNamedByPatches()
{
    IOPluginStub *stub = stubOf(m_doc);
    InputOutputMap *iom = m_doc->inputOutputMap();

    // A patch aimed at a node nothing has answered from -- what a workspace
    // built on the rig looks like when it is opened anywhere else.
    QVERIFY(iom->setOutputPatch(0, stub->name(), "", 0, false, 0) == true);
    iom->outputPatch(0, 0)->setPluginParameter("outputIP", "10.9.9.9");

    ConnectionsTree tree(m_doc);
    stub->m_probed.clear();
    tree.slotRescan();

    QVERIFY2(stub->m_probed.contains("10.9.9.9"),
             "an address a patch points at was not probed");
}

/****************************************************************************
 * Live input activity
 ****************************************************************************/

void ConnectionsTree_Test::inputActivityTintsTheUniverseRow()
{
    IOPluginStub *stub = stubOf(m_doc);
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setInputPatch(0, stub->name(), "", 0) == true);

    ConnectionsTree tree(m_doc);
    tree.show();
    tree.refresh();

    QList<QTreeWidgetItem *> unis = itemsOfKind(tree.m_tree, KIND_UNIVERSE);
    if (unis.isEmpty())
    {
        // Folded rows are a port AND a universe, so look for the universe role
        // rather than the kind.
        foreach (QTreeWidgetItem *it, allItems(tree.m_tree))
        {
            if (it->data(COL_NAME, ROLE_UNIVERSE).isValid())
                unis << it;
        }
    }
    QVERIFY2(unis.isEmpty() == false, "no universe row to light up");

    tree.slotInputActivity(0, 9, 127);

    bool tinted = false;
    foreach (QTreeWidgetItem *it, allItems(tree.m_tree))
    {
        if (it->data(COL_NAME, ROLE_UNIVERSE).isValid()
                && it->data(COL_NAME, ROLE_UNIVERSE).toUInt() == 0
                && it->toolTip(COL_DETAIL).contains("channel 9 = 127"))
            tinted = true;
    }
    QVERIFY2(tinted, "the universe that received input was not marked");

    // Another universe's traffic must not light this one.
    tree.slotActivityTimeout();
    tree.slotInputActivity(3, 1, 1);
    foreach (QTreeWidgetItem *it, allItems(tree.m_tree))
    {
        if (it->data(COL_NAME, ROLE_UNIVERSE).isValid()
                && it->data(COL_NAME, ROLE_UNIVERSE).toUInt() == 0)
            QVERIFY(it->toolTip(COL_DETAIL).isEmpty());
    }

    // The tint decays rather than latching on forever.
    tree.slotActivityTimeout();
    QVERIFY(tree.m_activeUniverses.isEmpty());
}

/****************************************************************************
 * Capabilities recovered from the Detailed tab
 ****************************************************************************/

void ConnectionsTree_Test::passthroughIsReadableAndSettableHere()
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->universesCount() > 0);

    QVERIFY(iom->getUniversePassthrough(0) == false);

    /* The tree's menu action reads and writes exactly this pair, and this was
       the only setting in the application with a single point of access -- one
       reorganisation of the Detailed tab and it became unreachable. */
    iom->setUniversePassthrough(0, true);
    QVERIFY(iom->getUniversePassthrough(0) == true);

    iom->setUniversePassthrough(0, false);
    QVERIFY(iom->getUniversePassthrough(0) == false);
}

void ConnectionsTree_Test::protocolRowCarriesThePluginDescription()
{
    IOPluginStub *stub = stubOf(m_doc);
    stub->m_linesAreHardware = true;   // so the protocol row survives filtering

    ConnectionsTree tree(m_doc);
    tree.refresh();

    QList<QTreeWidgetItem *> plugins = itemsOfKind(tree.m_tree, KIND_PLUGIN);
    QVERIFY(plugins.isEmpty() == false);

    /* Same source the Detailed pane renders, so the two cannot disagree about
       what a protocol is or whether it is working. */
    const QString expected =
        m_doc->inputOutputMap()->pluginDescription(stub->name());
    if (expected.isEmpty())
        QSKIP("the stub plugin reports no description to show");

    QVERIFY2(plugins.at(0)->toolTip(COL_NAME).isEmpty() == false,
             "the protocol row carries no description tooltip");
    QCOMPARE(plugins.at(0)->toolTip(COL_NAME), expected);
}

/****************************************************************************
 * Tooltips
 ****************************************************************************/

void ConnectionsTree_Test::propertyTooltipRendersPairs()
{
    QList<QPair<QString, QString> > props;
    QVERIFY(ConnectionsTree::propertyTooltip("CR041R", props).isEmpty());

    props << QPair<QString, QString>("Firmware", "14");
    props << QPair<QString, QString>("Port 1", "0:0:1 · SHORT DETECTED");

    const QString html = ConnectionsTree::propertyTooltip("CR041R", props);
    QVERIFY(html.contains("CR041R"));
    QVERIFY(html.contains("Firmware"));
    QVERIFY(html.contains("SHORT DETECTED"));
    QVERIFY(html.contains("<table"));

    // Values are escaped, so a node whose name contains markup cannot inject
    // it into the tooltip.
    QList<QPair<QString, QString> > evil;
    evil << QPair<QString, QString>("Name", "<b>not bold</b>");
    const QString safe = ConnectionsTree::propertyTooltip("x", evil);
    QVERIFY(safe.contains("&lt;b&gt;not bold&lt;/b&gt;"));
}

void ConnectionsTree_Test::deviceRowCarriesItsPropertiesAsATooltip()
{
    IOPluginStub *stub = stubOf(m_doc);
    QLCIOPlugin::Device d = makeDevice(0, "CR041R", "172.18.2.10");
    d.properties << QPair<QString, QString>("Firmware", "14");
    d.properties << QPair<QString, QString>("Port 1", "0:0:1 · SHORT DETECTED");
    stub->m_devices << d;

    ConnectionsTree tree(m_doc);
    tree.refresh();

    QTreeWidgetItem *dev = itemWithAddress(tree.m_tree, "172.18.2.10");
    QVERIFY(dev != NULL);

    // On every column: the pointer lands wherever the row is widest, and a
    // tooltip that only exists over one cell reads as no tooltip at all.
    for (int c = COL_NAME; c <= COL_CARRIES; c++)
    {
        QVERIFY(dev->toolTip(c).contains("Firmware"));
        QVERIFY(dev->toolTip(c).contains("SHORT DETECTED"));
    }
}

/* A node heard on the cable but on no network this computer has an address
   on -- new, still on its factory 2.x.x.x -- is listed, amber, with what to
   do about it first in its detail, not presented as a usable green node. */
void ConnectionsTree_Test::deviceNeedingAttentionSaysSoOnItsRow()
{
    IOPluginStub *stub = stubOf(m_doc);
    QLCIOPlugin::Device fresh = makeDevice(0, "New node", "2.0.0.5");
    fresh.attention = "on its factory Art-Net address, not this network: set its IP";
    stub->m_devices << fresh << makeDevice(0, "CR041R", "172.18.2.10");

    ConnectionsTree tree(m_doc);
    tree.refresh();

    QTreeWidgetItem *dev = itemWithAddress(tree.m_tree, "2.0.0.5");
    QVERIFY(dev != NULL);
    QVERIFY(dev->text(COL_DETAIL).startsWith(fresh.attention));
    QCOMPARE(dev->background(COL_NAME).color(), QColor(245, 166, 35, 40));

    QTreeWidgetItem *ok = itemWithAddress(tree.m_tree, "172.18.2.10");
    QVERIFY(ok != NULL);
    QVERIFY(ok->text(COL_DETAIL).contains("set its IP") == false);
    QCOMPARE(ok->background(COL_NAME).color(), QColor(46, 125, 50, 40));
}

/* "wasting a lot of space in the connections view with the top panel": the
   explanation is one line beside the controls (the rest on hover), and the
   list and output take the height. */
void ConnectionsTree_Test::theListTakesTheHeightNotTheHeader()
{
    ConnectionsTree tree(m_doc);
    tree.resize(1200, 900);
    tree.show();
    QVERIFY(QTest::qWaitForWindowExposed(&tree));
    QLabel *hint = tree.findChild<QLabel *>("connectionsHint");
    QVERIFY(hint != nullptr);
    QVERIFY(!hint->wordWrap());
    QVERIFY2(hint->toolTip().contains("following the signal outward"), "the full explanation on hover");
    QVERIFY2(hint->height() < 40, qPrintable(QString("hint is %1 px tall").arg(hint->height())));
    QVERIFY2(tree.m_tree->height() > 900 - 120,
             qPrintable(QString("the list is %1 px of 900").arg(tree.m_tree->height())));
}

/* UX-34: at 1024 wide the bar ran past the page -- Rescan read "Resca" and
   a scroll bar came in over the list. The hint gives way first (shortened,
   then gone; all of it on hover), so the buttons stay whole. */
void ConnectionsTree_Test::theHintGivesWayBeforeRescan()
{
    ConnectionsTree tree(m_doc);
    QLabel *hint = tree.findChild<QLabel *>("connectionsHint");
    QVERIFY(hint != nullptr);
    QWidget *barRow = tree.m_rescan->parentWidget();
    QScrollArea *bar = qobject_cast<QScrollArea *>(barRow->parentWidget()->parentWidget());
    QVERIFY(bar != nullptr);
    // Narrower than the whole row by half the hint: only the hint can give.
    const int rowWidth = barRow->sizeHint().width();
    const int width = rowWidth - hint->sizeHint().width() / 2 + 12;
    tree.resize(width, 700);
    tree.show();
    QVERIFY(QTest::qWaitForWindowExposed(&tree));
    QCoreApplication::processEvents();
    QVERIFY2(bar->horizontalScrollBar()->maximum() == 0,
             qPrintable(QString("the bar scrolls by %1 px at %2 wide (row %3)")
                        .arg(bar->horizontalScrollBar()->maximum()).arg(width).arg(rowWidth)));
    const QRect rescan(tree.m_rescan->mapTo(bar->viewport(), QPoint(0, 0)), tree.m_rescan->size());
    QVERIFY2(bar->viewport()->rect().contains(rescan),
             qPrintable(QString("Rescan at %1..%2 of %3").arg(rescan.left()).arg(rescan.right())
                        .arg(bar->viewport()->width())));
    QVERIFY(hint->text() != QString("Right-click a row for what it can do"));   // it gave way
    QVERIFY(hint->toolTip().contains("following the signal outward"));

    // Wide enough again: the hint whole.
    tree.resize(rowWidth + 100, 700);
    QCoreApplication::processEvents();
    QTRY_COMPARE(hint->text(), QString("Right-click a row for what it can do"));
}

/* "for universes can we have a way to refactor the layout to remove
   universes that aren't used .. or .. an 'active' only view?" */
void ConnectionsTree_Test::byUniverseShowsOnlyTheUniversesInUse()
{
    InputOutputMap *io = m_doc->inputOutputMap();
    while (io->universesCount() < 4)
        io->addUniverse();
    Fixture *fx = new Fixture(m_doc);
    fx->setChannels(3);
    fx->setUniverse(1);                              // universe 2 carries a fixture
    fx->setAddress(0);
    QVERIFY(m_doc->addFixture(fx));

    ConnectionsTree tree(m_doc);
    tree.m_byUniverse->setChecked(true);
    QCOMPARE(tree.m_showUnused->text(), QString("Show unused universes"));
    tree.m_showUnused->setChecked(false);
    tree.refresh();
    QStringList shown;
    QString note;
    for (int i = 0; i < tree.m_tree->topLevelItemCount(); ++i)
    {
        QTreeWidgetItem *it = tree.m_tree->topLevelItem(i);
        if (it->data(0, Qt::UserRole + 1).toUInt() == 0 && it->text(0).contains("hidden"))
            note = it->text(0);
        else
            shown << it->text(0);
    }
    QVERIFY2(shown.join(",").contains("2:"), qPrintable(shown.join(",")));
    for (const QString &s : shown)
        QVERIFY2(!s.startsWith("3:") && !s.startsWith("4:"), qPrintable(shown.join(",")));
    QVERIFY2(note.contains("hidden"), qPrintable(note));

    tree.m_showUnused->setChecked(true);             // all of them again
    tree.refresh();
    QStringList all;
    for (int i = 0; i < tree.m_tree->topLevelItemCount(); ++i)
        all << tree.m_tree->topLevelItem(i)->text(0);
    QVERIFY2(all.join(",").contains("3:") && all.join(",").contains("4:"), qPrintable(all.join(",")));
    QVERIFY(!all.join(",").contains("hidden"));
    tree.m_byUniverse->setChecked(false);
}

/****************************************************************************
 * Search and sort
 ****************************************************************************/

/** The universes on screen, top to bottom (By universe). */
static QList<quint32> shownUniverseOrder(QTreeWidget *tree)
{
    QList<quint32> out;
    for (int i = 0; i < tree->topLevelItemCount(); i++)
    {
        QTreeWidgetItem *it = tree->topLevelItem(i);
        const int kind = it->data(COL_NAME, ROLE_KIND).toInt();
        if ((kind == KIND_UNIVERSE || kind == KIND_UNPATCHED_UNIVERSE) && it->isHidden() == false)
            out << it->data(COL_NAME, ROLE_UNIVERSE).toUInt();
    }
    return out;
}

void ConnectionsTree_Test::searchHidesWhatDoesNotMatch()
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    while (iom->universesCount() < 4)
        iom->addUniverse();
    iom->universe(0)->setName("Front wash");
    iom->universe(1)->setName("Back light");
    iom->universe(2)->setName("Steps");
    iom->universe(3)->setName("Front spots");

    ConnectionsTree tree(m_doc);
    showUniverseList(tree);
    tree.m_refreshTimer->stop();
    QLineEdit *search = tree.findChild<QLineEdit *>("connectionsSearch");
    QVERIFY(search != nullptr);
    QVERIFY(search->isVisibleTo(&tree));
    QVERIFY(search->placeholderText().startsWith("Search"));
    QCOMPARE(shownUniverseOrder(tree.m_tree), QList<quint32>() << 0 << 1 << 2 << 3);

    search->setText("FRONT");                         // any case
    QCOMPARE(shownUniverseOrder(tree.m_tree), QList<quint32>() << 0 << 3);
    // Show control & sync has no "front": gone too.
    for (int i = 0; i < tree.m_tree->topLevelItemCount(); i++)
    {
        QTreeWidgetItem *it = tree.m_tree->topLevelItem(i);
        if (it->data(COL_NAME, ROLE_KIND).toInt() == KIND_SHOWCONTROL_BRANCH)
            QVERIFY(it->isHidden());
    }

    // The rebuild every five seconds keeps the search.
    tree.refresh();
    QCOMPARE(shownUniverseOrder(tree.m_tree), QList<quint32>() << 0 << 3);

    // Into the wiring and back: still searched.
    tree.m_byUniverse->setChecked(false);
    tree.m_byUniverse->setChecked(true);
    QCOMPARE(shownUniverseOrder(tree.m_tree), QList<quint32>() << 0 << 3);

    search->setText("nothing like it");
    QCOMPARE(shownUniverseOrder(tree.m_tree), QList<quint32>());

    search->clear();
    QCOMPARE(shownUniverseOrder(tree.m_tree), QList<quint32>() << 0 << 1 << 2 << 3);
    QVERIFY(tree.m_searchShown == false);

    // ⌘F: to the search.
    tree.m_tree->setFocus();
    QShortcut *find = tree.findChild<QShortcut *>("connectionsFind");
    QVERIFY(find != nullptr);
    QCOMPARE(find->key(), QKeySequence(QKeySequence::Find));
    emit find->activated();
    QVERIFY(search->hasFocus() || QApplication::focusWidget() == search
            || tree.isActiveWindow() == false);         // offscreen may not focus
}

void ConnectionsTree_Test::searchFindsADeviceInTheWiring()
{
    IOPluginStub *stub = stubOf(m_doc);
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setOutputPatch(0, stub->name(), "", 0, false, 0));

    ConnectionsTree tree(m_doc);
    tree.resize(1000, 600);
    tree.show();
    tree.m_refreshTimer->stop();
    tree.refresh();
    QLineEdit *search = tree.findChild<QLineEdit *>("connectionsSearch");
    QVERIFY(search != nullptr);

    // The interface universe 0 goes out on, by its name.
    const QList<QTreeWidgetItem *> lines = itemsOfKind(tree.m_tree, KIND_LINE);
    QVERIFY(lines.isEmpty() == false);
    QTreeWidgetItem *lineRow = lines.first();
    QVERIFY(lineRow != nullptr);
    const QString words = lineRow->text(COL_NAME);
    QVERIFY(words.isEmpty() == false);

    // The host and protocol above it stay, so it has a place to show.
    lineRow->parent()->setExpanded(false);
    search->setText(words);
    QTreeWidgetItem *found = nullptr;
    foreach (QTreeWidgetItem *it, allItems(tree.m_tree))
        if (it->text(COL_NAME) == words)
            found = it;
    QVERIFY(found != nullptr);
    QVERIFY(found->isHidden() == false);
    for (QTreeWidgetItem *up = found->parent(); up != nullptr; up = up->parent())
    {
        QVERIFY(up->isHidden() == false);
        QVERIFY2(up->isExpanded(), qPrintable(up->text(COL_NAME) + " folded over the match"));
    }
    // What it carries shows under it: a match shows whole.
    for (int c = 0; c < found->childCount(); c++)
        QVERIFY(found->child(c)->isHidden() == false);
    /* Folded, and opened, by hand while searching: the rebuild every five
       seconds keeps both, not the search's own opening again. */
    auto rowNamed = [&](const QString &name) -> QTreeWidgetItem * {
        foreach (QTreeWidgetItem *it, allItems(tree.m_tree))
            if (it->text(COL_NAME) == name)
                return it;
        return nullptr;
    };
    QVERIFY(found->childCount() > 0);
    found->setExpanded(true);
    tree.refresh();
    found = rowNamed(words);
    QVERIFY(found != nullptr && found->isExpanded() && found->isHidden() == false);
    found->parent()->setExpanded(false);
    tree.refresh();
    found = rowNamed(words);
    QVERIFY(found != nullptr);
    QVERIFY2(found->parent()->isExpanded() == false, "a branch folded while searching opened itself");
    // A row with no match beside it is hidden.
    int hidden = 0;
    foreach (QTreeWidgetItem *it, allItems(tree.m_tree))
        if (it->isHidden())
            hidden++;
    QVERIFY(hidden > 0);

    // Cleared: the branch folded before the search is folded again.
    search->clear();
    foreach (QTreeWidgetItem *it, allItems(tree.m_tree))
        QVERIFY(it->isHidden() == false);
    foreach (QTreeWidgetItem *it, allItems(tree.m_tree))
        if (it->text(COL_NAME) == words && it->parent() != nullptr)
            QVERIFY2(it->parent()->isExpanded() == false, "the search's opening was kept");
}

/** By universe, universes 0..3 sent by Art-Net to @p ips, in that order. */
static void patchToAddresses(Doc *doc, const QStringList &ips)
{
    IOPluginStub *stub = stubOf(doc);
    stub->m_nameOverride = "ArtNet";
    stub->m_supportsTargets = true;                   // sent to a node, by its IP
    InputOutputMap *iom = doc->inputOutputMap();
    while (iom->universesCount() < quint32(ips.size()))
        iom->addUniverse();
    for (int i = 0; i < ips.size(); i++)
    {
        QVERIFY(iom->setOutputPatch(i, stub->name(), "", 0, false, 0));
        if (ips.at(i).isEmpty() == false)
            iom->universe(i)->outputPatch(0)->setPluginParameter("outputIP", ips.at(i));
    }
}

/** Click a column's header as a hand does: only one on screen can be, the
 *  list scrolled to it first if need be. */
static void clickHeader(ConnectionsTree &tree, int column)
{
    QApplication::processEvents();              // the scroll bar's range follows the columns later
    QHeaderView *header = tree.m_tree->header();
    QTreeView *frozen = tree.m_tree->findChild<QTreeView *>("connectionsFrozenName");
    if (frozen != nullptr && frozen->isVisible() == false)
        frozen = nullptr;
    int from = 0;                               // where the list's own header is in view
    if (frozen != nullptr && column == COL_NAME)
        header = frozen->header();              // the name that stays put, over the list's own
    else if (frozen != nullptr)
        from = frozen->width();
    QVERIFY2(header->isSectionHidden(column) == false, "no such column on screen");
    const int width = header->viewport()->width();
    const int over = header->sectionViewportPosition(column) + header->sectionSize(column) - width;
    if (over > 0 && column != COL_NAME)
    {
        QScrollBar *bar = tree.m_tree->horizontalScrollBar();
        bar->setValue(bar->value() + qMin(over, header->sectionViewportPosition(column) - from));
        QApplication::processEvents();
    }
    const int left = qMax(from, header->sectionViewportPosition(column));
    const int right = qMin(width, header->sectionViewportPosition(column) + header->sectionSize(column));
    QVERIFY2(right - left > 8, qPrintable(QString("column %1 is not in view: %2 to %3 of %4")
                                              .arg(column).arg(left).arg(right).arg(width)));
    const QPoint at((left + right) / 2, header->height() / 2);
    QTest::mouseClick(header->viewport(), Qt::LeftButton, Qt::NoModifier, at);
    QApplication::processEvents();
}

void ConnectionsTree_Test::byUniverseSortsByIpAsNumbers()
{
    /* .211 before .9 as text; .9 first as a number. Universe 3 broadcasts,
       5 goes nowhere, 6 goes two ways: by its first, .50. */
    patchToAddresses(m_doc, QStringList() << "172.18.2.211" << "172.18.2.9"
                                          << "172.18.2.30" << QString() << "10.0.0.1");
    InputOutputMap *iom = m_doc->inputOutputMap();
    while (iom->universesCount() < 7)
        iom->addUniverse();
    QVERIFY(iom->setOutputPatch(6, "ArtNet", "", 0, false, 0));
    QVERIFY(iom->setOutputPatch(6, "ArtNet", "", 1, false, 1));
    iom->universe(6)->outputPatch(0)->setPluginParameter("outputIP", "172.18.2.50");
    iom->universe(6)->outputPatch(1)->setPluginParameter("outputIP", "172.18.2.1");
    const QList<quint32> byNumber = QList<quint32>() << 0 << 1 << 2 << 3 << 4 << 5 << 6;
    const QList<quint32> up = QList<quint32>() << 4 << 1 << 2 << 6 << 0 << 3 << 5;
    const QList<quint32> down = QList<quint32>() << 0 << 6 << 2 << 1 << 4 << 3 << 5;

    ConnectionsTree tree(m_doc);
    showUniverseList(tree);
    tree.m_refreshTimer->stop();
    QCOMPARE(shownUniverseOrder(tree.m_tree), byNumber);
    QCOMPARE(universeRow(tree.m_tree, 1)->text(COL_OUTPUT), QString("172.18.2.9"));
    QCOMPARE(universeRow(tree.m_tree, 5)->text(COL_OUTPUT), QString("not patched"));
    QCOMPARE(universeRow(tree.m_tree, 6)->childCount(), 2);
    QVERIFY(tree.m_tree->header()->isSortIndicatorShown() == false);

    /* Target is the column with the IPs in it (bench M10): clicked there,
       and all of it in view beside the name with no scrolling. */
    {
        const QHeaderView *h = tree.m_tree->header();
        QVERIFY2(h->sectionViewportPosition(COL_OUTPUT) + h->sectionSize(COL_OUTPUT) <= h->viewport()->width(),
                 qPrintable(QString("Target ends at %1 of %2")
                                .arg(h->sectionViewportPosition(COL_OUTPUT) + h->sectionSize(COL_OUTPUT))
                                .arg(h->viewport()->width())));
    }
    clickHeader(tree, COL_OUTPUT);
    QCOMPARE(tree.m_tree->horizontalScrollBar()->value(), 0);
    QCOMPARE(shownUniverseOrder(tree.m_tree), up);
    QVERIFY(tree.m_tree->header()->isSortIndicatorShown());
    QCOMPARE(tree.m_tree->header()->sortIndicatorSection(), COL_OUTPUT);
    QCOMPARE(tree.m_tree->header()->sortIndicatorOrder(), Qt::AscendingOrder);
    QVERIFY(universeRow(tree.m_tree, 6)->isExpanded());

    // Again: the other way, the ones with no IP still last.
    clickHeader(tree, COL_OUTPUT);
    QCOMPARE(shownUniverseOrder(tree.m_tree), down);
    QCOMPARE(tree.m_tree->header()->sortIndicatorOrder(), Qt::DescendingOrder);

    // Remembered: a new list comes up sorted the same.
    {
        ConnectionsTree again(m_doc);
        showUniverseList(again);
        again.m_refreshTimer->stop();
        QCOMPARE(shownUniverseOrder(again.m_tree), down);
        QVERIFY(again.m_tree->header()->isSortIndicatorShown());
    }

    // A third time: number order, no arrow.
    clickHeader(tree, COL_OUTPUT);
    QCOMPARE(shownUniverseOrder(tree.m_tree), byNumber);
    QVERIFY(tree.m_tree->header()->isSortIndicatorShown() == false);

    // The name: by universe number, down then up.
    clickHeader(tree, COL_NAME);
    clickHeader(tree, COL_NAME);
    QCOMPARE(shownUniverseOrder(tree.m_tree), QList<quint32>() << 6 << 5 << 4 << 3 << 2 << 1 << 0);

    /* The wiring: a click there sorts nothing, and shows no arrow. Its first
       row is this computer, the name column as wide as its name: a long one
       puts Detail outside the list, a scroll away. */
    tree.m_byUniverse->setChecked(false);
    QVERIFY(tree.m_tree->header()->isSortIndicatorShown() == false);
    QVERIFY(tree.m_tree->topLevelItem(0) != nullptr);
    tree.m_tree->topLevelItem(0)->setText(COL_NAME, QString(60, QLatin1Char('W')));
    QApplication::processEvents();
    QVERIFY(tree.m_tree->header()->sectionViewportPosition(COL_DETAIL) > tree.m_tree->viewport()->width());
    const int before = tree.m_sortColumn;
    clickHeader(tree, COL_DETAIL);
    QCOMPARE(tree.m_sortColumn, before);
}

void ConnectionsTree_Test::byUniverseSortsAndSearchesTheColumnsOnScreen()
{
    patchToAddresses(m_doc, QStringList() << "172.18.2.211" << "172.18.2.9" << "172.18.2.30");
    InputOutputMap *iom = m_doc->inputOutputMap();
    // U by number: 0:1:3 (19) after 15.
    iom->universe(0)->outputPatch(0)->setPluginParameter("outputUni", 0x13);
    iom->universe(1)->outputPatch(0)->setPluginParameter("outputUni", 15);
    iom->universe(2)->outputPatch(0)->setPluginParameter("outputUni", 2);
    iom->universe(1)->outputPatch(0)->setPluginParameter("transmitMode", "Full");
    iom->universe(2)->outputPatch(0)->setPluginParameter("transmitMode", "Partial");
    iom->setTargetAlias("172.18.2.9", "Stage rack");
    const QList<quint32> byNumber = QList<quint32>() << 0 << 1 << 2 << 3;

    ConnectionsTree tree(m_doc);
    showUniverseList(tree);
    tree.m_refreshTimer->stop();
    QCOMPARE(universeRow(tree.m_tree, 0)->text(COL_U), QString("0:1:3"));
    clickHeader(tree, COL_U);
    QCOMPARE(shownUniverseOrder(tree.m_tree), QList<quint32>() << 2 << 1 << 0 << 3);
    clickHeader(tree, COL_U);
    clickHeader(tree, COL_U);
    QCOMPARE(shownUniverseOrder(tree.m_tree), byNumber);

    /* Sorted by a column that is then taken off the list: number order, not
       an order nothing on screen explains; back with the column. */
    tree.setUniverseColumnShown("mode", true);
    QApplication::processEvents();
    clickHeader(tree, COL_MODE);
    QCOMPARE(shownUniverseOrder(tree.m_tree), QList<quint32>() << 1 << 2 << 0 << 3);
    tree.setUniverseColumnShown("mode", false);
    QCOMPARE(shownUniverseOrder(tree.m_tree), byNumber);
    QVERIFY(tree.m_tree->header()->isSortIndicatorShown() == false);
    tree.setUniverseColumnShown("mode", true);
    QCOMPARE(shownUniverseOrder(tree.m_tree), QList<quint32>() << 1 << 2 << 0 << 3);
    tree.slotHeaderClicked(COL_MODE);
    tree.slotHeaderClicked(COL_MODE);
    QCOMPARE(shownUniverseOrder(tree.m_tree), byNumber);

    // The words of a hidden column find nothing; shown, they do.
    QLineEdit *search = tree.findChild<QLineEdit *>("connectionsSearch");
    search->setText("standard");
    QCOMPARE(shownUniverseOrder(tree.m_tree), QList<quint32>() << 0);
    tree.setUniverseColumnShown("mode", false);
    QCOMPARE(shownUniverseOrder(tree.m_tree), QList<quint32>());

    // P is only "A" and Target only an IP: found by what they stand for.
    search->setText("artnet");
    QCOMPARE(shownUniverseOrder(tree.m_tree), QList<quint32>() << 0 << 1 << 2);
    search->setText("stage rack");
    QCOMPARE(shownUniverseOrder(tree.m_tree), QList<quint32>() << 1);
}

void ConnectionsTree_Test::searchReadsNamesNotCounts()
{
    patchToAddresses(m_doc, QStringList() << "10.0.0.1" << "10.0.0.3" << "10.0.0.4");
    InputOutputMap *iom = m_doc->inputOutputMap();
    const QStringList names = QStringList() << "Front" << "Back" << "Steps" << "Spare";
    for (int i = 0; i < names.count(); i++)
        iom->universe(i)->setName(names.at(i));
    for (int i = 0; i < 3; i++)
    {
        iom->universe(i)->outputPatch(0)->setPluginParameter("outputUni", i);
        Fixture *fxi = new Fixture(m_doc);
        fxi->setChannels(26);
        fxi->setUniverse(i);
        fxi->setAddress(0);
        QVERIFY(m_doc->addFixture(fxi));
    }
    IOPluginStub *stub = stubOf(m_doc);
    iom->setTargetAlias("10.0.0.3", "Trap room");
    iom->setLineAlias("ArtNet", stub->outputs().first(), "Stage net");

    ConnectionsTree tree(m_doc);
    showUniverseList(tree);
    tree.m_refreshTimer->stop();
    QLineEdit *search = tree.findChild<QLineEdit *>("connectionsSearch");
    QTreeWidgetItem *back = universeRow(tree.m_tree, 1);
    QVERIFY2(back->text(COL_CARRIES).contains("26/512"), qPrintable(back->text(COL_CARRIES)));
    QVERIFY2(back->toolTip(COL_OUTPUT).contains("universe 0:0:1")
             && back->toolTip(COL_OUTPUT).contains("via Stage net"), qPrintable(back->toolTip(COL_OUTPUT)));

    // "2" is universe 2 (Back) and U 2 (Steps), not the 26 in every Carries.
    search->setText("2");
    QCOMPARE(shownUniverseOrder(tree.m_tree), QList<quint32>() << 1 << 2);
    foreach (const QString &words, QStringList() << "26" << "512" << "fx" << "universe 0:0" << "0:0:1")
    {
        search->setText(words);
        QVERIFY2(shownUniverseOrder(tree.m_tree).isEmpty(), qPrintable(words));
    }
    // The names and the address still are.
    search->setText("trap room");
    QCOMPARE(shownUniverseOrder(tree.m_tree), QList<quint32>() << 1);
    search->setText("10.0.0.4");
    QCOMPARE(shownUniverseOrder(tree.m_tree), QList<quint32>() << 2);
    search->setText("stage net");
    QCOMPARE(shownUniverseOrder(tree.m_tree), QList<quint32>() << 0 << 1 << 2);

    // In the wiring too: a universe is found by its name, not its count.
    tree.m_byUniverse->setChecked(false);
    search->setText("26/512");
    foreach (QTreeWidgetItem *it, allItems(tree.m_tree))
        QVERIFY2(it->isHidden(), qPrintable(it->text(COL_NAME)));
    search->setText("back");
    int shown = 0;
    foreach (QTreeWidgetItem *it, allItems(tree.m_tree))
        if (it->isHidden() == false && it->text(COL_NAME).contains("Back"))
            shown++;
    QVERIFY(shown > 0);
}

void ConnectionsTree_Test::byUniverseSortKeepsThePickAndHoldsThroughARebuild()
{
    // Universe 3 is not patched: its cells are empty, last.
    patchToAddresses(m_doc, QStringList() << "172.18.2.211" << "172.18.2.9" << "172.18.2.30");
    ConnectionsTree tree(m_doc);
    showUniverseList(tree);
    tree.m_refreshTimer->stop();
    clickUniverse(tree, 2);
    QCOMPARE(tree.selectedUniverse(), quint32(2));

    clickHeader(tree, COL_OUTPUT);
    QCOMPARE(shownUniverseOrder(tree.m_tree), QList<quint32>() << 1 << 2 << 0 << 3);
    QCOMPARE(tree.selectedUniverse(), quint32(2));
    QVERIFY(universeRow(tree.m_tree, 2)->isSelected());

    // The rebuild every five seconds: the same order, the same pick.
    tree.refresh();
    QCOMPARE(shownUniverseOrder(tree.m_tree), QList<quint32>() << 1 << 2 << 0 << 3);
    QCOMPARE(tree.selectedUniverse(), quint32(2));

    // Sorted and searched together.
    QLineEdit *search = tree.findChild<QLineEdit *>("connectionsSearch");
    search->setText("172.18.2.2");                    // .211 alone
    QCOMPARE(shownUniverseOrder(tree.m_tree), QList<quint32>() << 0);
    search->clear();
    QCOMPARE(shownUniverseOrder(tree.m_tree), QList<quint32>() << 1 << 2 << 0 << 3);
}

QTEST_MAIN(ConnectionsTree_Test)

void ConnectionsTree_Test::byUniverseListsEveryUniverseWithWhereItGoes()
{
    IOPluginStub *stub = stubOf(m_doc);
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setOutputPatch(0, stub->name(), "", 0, false, 0) == true);
    iom->setUniverseName(0, "U01-CS1");
    iom->setTargetAlias("172.18.2.211", "CS1");

    ConnectionsTree tree(m_doc);
    QVERIFY(tree.applyTarget(0, stub->name(), 0, "172.18.2.211", 0) == true);
    tree.m_showUnused->setChecked(true);         // every one, used or not
    tree.m_byUniverse->setChecked(true);

    // Every universe, in number order -- patched or not.
    QCOMPARE(tree.m_tree->topLevelItemCount(), int(iom->universesCount()));
    QTreeWidgetItem *first = tree.m_tree->topLevelItem(0);
    QCOMPARE(first->text(COL_NAME), QString("1: U01-CS1"));
    // Where it goes in a sentence, the node by its name: on the Output cell.
    QVERIFY2(first->toolTip(COL_OUTPUT).contains("CS1 (172.18.2.211)"),
             qPrintable(first->toolTip(COL_OUTPUT)));
    QCOMPARE(first->data(COL_NAME, ROLE_KIND).toInt(), KIND_UNIVERSE);   // the wiring view's actions
    QCOMPARE(first->data(COL_NAME, ROLE_PLUGIN).toString(), stub->name());
    QTreeWidgetItem *second = tree.m_tree->topLevelItem(1);
    QCOMPARE(second->text(COL_OUTPUT), QString("not patched"));
    QCOMPARE(second->data(COL_NAME, ROLE_KIND).toInt(), 6);              // KIND_UNPATCHED_UNIVERSE

    // Renamed inline, as in the wiring view.
    second->setText(COL_NAME, "2: Spare");
    QCOMPARE(iom->getUniverseNameByID(1), QString("Spare"));

    // Back to the wiring: a tree again.
    tree.m_byUniverse->setChecked(false);
    QVERIFY(tree.m_tree->rootIsDecorated());
    QVERIFY(!itemsOfKind(tree.m_tree, KIND_PLUGIN).isEmpty());
}

/****************************************************************************
 * Output problems
 ****************************************************************************/

static QList<QTreeWidgetItem *> rowsWithText(QTreeWidget *tree, const QString &text)
{
    QList<QTreeWidgetItem *> out;
    /* Detail in the wiring; By universe, the Output cell's whole text. */
    foreach (QTreeWidgetItem *it, allItems(tree))
        if (it->text(COL_DETAIL).contains(text) || it->toolTip(COL_OUTPUT).contains(text))
            out << it;
    return out;
}

void ConnectionsTree_Test::outputProblemsShowOnTheRowAndClear()
{
    IOPluginStub *stub = stubOf(m_doc);
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setOutputPatch(0, stub->name(), "", 0, false, 0) == true);

    const QString problem("Art-Net to 172.18.2.50: not reachable since 20:14");
    stub->m_outputProblems[0] = QStringList() << problem;

    ConnectionsTree tree(m_doc);
    tree.refresh();

    QList<QTreeWidgetItem *> rows = rowsWithText(tree.m_tree, problem);
    QCOMPARE(rows.count(), 1);
    QVERIFY(rows.first()->data(COL_NAME, ROLE_UNIVERSE).toUInt() == 0);
    QCOMPARE(rows.first()->foreground(COL_DETAIL).color(), QColor(220, 90, 90));
    QVERIFY(rows.first()->toolTip(COL_NAME).contains("not reachable since 20:14"));

    // The universe list says it too
    tree.m_byUniverse->setChecked(true);
    rows = rowsWithText(tree.m_tree, problem);
    QCOMPARE(rows.count(), 1);
    QCOMPARE(rows.first()->text(COL_NAME).left(2), QString("1:"));
    // ... on its Output cell, Detail not being there: ⚠, red, why on hover.
    QVERIFY(tree.m_tree->isColumnHidden(COL_DETAIL));
    QVERIFY2(rows.first()->text(COL_OUTPUT).startsWith(QString::fromUtf8("⚠ ")),
             qPrintable(rows.first()->text(COL_OUTPUT)));
    QCOMPARE(rows.first()->foreground(COL_OUTPUT).color(), QColor(220, 90, 90));
    QVERIFY(rows.first()->toolTip(COL_OUTPUT).contains("Cannot be reached now:"));

    // Fixed: the plugin says so, the tree (on screen) catches up by itself
    tree.m_byUniverse->setChecked(false);
    tree.show();
    stub->m_outputProblems.clear();
    stub->emitTargetProblemsChanged();
    QTRY_VERIFY(rowsWithText(tree.m_tree, problem).isEmpty());
    foreach (QTreeWidgetItem *it, allItems(tree.m_tree))
        QVERIFY(it->text(COL_DETAIL).contains("not reachable") == false);
}

void ConnectionsTree_Test::outputProblemsReachTheFooterOncePerProblem()
{
    IOPluginStub *stub = stubOf(m_doc);
    InputOutputMap *iom = m_doc->inputOutputMap();
    while (iom->universesCount() < 4)
        QVERIFY(iom->addUniverse());
    for (quint32 u = 0; u < 4; u++)
        QVERIFY(iom->setOutputPatch(u, stub->name(), "", 0, false, 0) == true);

    // One dead node behind universes 2 and 3; universe 4 has its own trouble
    const QString dead("Art-Net node CR041R (172.18.2.10): stopped answering since 20:14");
    const QString shorted("Art-Net node CS1 (172.18.2.211), port 1 (0:0:3): DMX output short since 20:15");
    stub->m_outputProblems[1] = QStringList() << dead;
    stub->m_outputProblems[2] = QStringList() << dead;
    stub->m_outputProblems[3] = QStringList() << shorted;

    AppUtil::updateFixtureReadiness(m_doc);
    ShowStatus::Entry e;
    foreach (const ShowStatus::Entry &x, ShowStatus::instance()->allEntries())
        if (x.key == "outputs.problems")
            e = x;
    QCOMPARE(e.key, QString("outputs.problems"));
    QCOMPARE(e.items.count(), 2);
    QCOMPARE(e.items.at(0), dead + " (universes 2 and 3)");
    QCOMPARE(e.items.at(1), shorted + " (universe 4)");
    // The fix opens the first universe each one hits
    QCOMPARE(e.itemData, (QVariantList{ 1u, 3u }));

    // Cleared once the plugin stops reporting it
    stub->m_outputProblems.clear();
    AppUtil::updateFixtureReadiness(m_doc);
    foreach (const ShowStatus::Entry &x, ShowStatus::instance()->allEntries())
        QVERIFY(x.key != "outputs.problems");
}

/** Right-click @p at in the tree's viewport the way a hand does: press,
    the context menu (closed again unpicked), release. */
static void rightClickAt(ConnectionsTree &tree, const QPoint &at)
{
    QWidget *vp = tree.m_tree->viewport();
    QTest::mousePress(vp, Qt::RightButton, Qt::NoModifier, at);
    QTimer::singleShot(0, []() {
        if (QWidget *m = QApplication::activePopupWidget())
            m->close();
    });
    QContextMenuEvent ev(QContextMenuEvent::Mouse, at, vp->mapToGlobal(at));
    QApplication::sendEvent(vp, &ev);
    QTest::mouseRelease(vp, Qt::RightButton, Qt::NoModifier, at);
    /* The menu closing hands focus back to the list -- what the offscreen
       platform, with no active window, does not do by itself. */
    QFocusEvent back(QEvent::FocusIn, Qt::PopupFocusReason);
    QApplication::sendEvent(tree.m_tree, &back);
    QApplication::processEvents();
}

/* "every time I open the right click menu in connections the connections
   list scrolls right": the menu holds the rebuild off, and the rebuild that
   follows (and every five-second one) put the current row back with
   setCurrentItem(row, 0) -- which Qt answers by scrolling sideways to show
   that cell, back to the left edge of the list. Rows are what is picked
   here, so neither a click (either button), the menu nor a rebuild moves the
   list sideways; going up and down still follows the current row. */
void ConnectionsTree_Test::clickingARowDoesNotScrollSideways()
{
    fourPortNode(m_doc);
    ConnectionsTree tree(m_doc);
    showUniverseList(tree);
    QSplitter *split = tree.m_outerSplit;
    QVERIFY(split != nullptr);
    split->setSizes(QList<int>() << 160 << 840);   // narrower than its columns
    QApplication::processEvents();
    QScrollBar *h = tree.m_tree->horizontalScrollBar();
    QVERIFY(h->maximum() > 0);

    const int y = tree.m_tree->visualItemRect(universeRow(tree.m_tree, 2)).center().y();
    const int right = tree.m_tree->viewport()->width() - 4;

    foreach (const int start, QList<int>() << 0 << h->maximum() / 2 << h->maximum())
    {
        h->setValue(start);
        rightClickAt(tree, QPoint(right, y));
        QCOMPARE(h->value(), start);
        rightClickAt(tree, QPoint(4, y));
        QCOMPARE(h->value(), start);
        QTest::mouseClick(tree.m_tree->viewport(), Qt::LeftButton, Qt::NoModifier,
                          QPoint(right, y));
        QApplication::processEvents();
        QCOMPARE(h->value(), start);
        QTest::mouseClick(tree.m_tree->viewport(), Qt::LeftButton, Qt::NoModifier,
                          QPoint(4, y));
        QApplication::processEvents();
        QCOMPARE(h->value(), start);
        QCOMPARE(tree.m_tree->currentItem(), universeRow(tree.m_tree, 2));

        tree.refresh();                             // the periodic rebuild
        QApplication::processEvents();
        QCOMPARE(h->value(), start);
    }

    // Arrow keys still bring the current row into view, up and down.
    split->setSizes(QList<int>() << 160 << 840);
    tree.resize(1000, 150);                        // short: the list scrolls
    QApplication::processEvents();
    QScrollBar *v = tree.m_tree->verticalScrollBar();
    QVERIFY(v->maximum() > 0);
    v->setValue(0);
    h->setValue(h->maximum() / 2);
    const int side = h->value();
    tree.m_tree->setFocus();
    QTest::keyClick(tree.m_tree, Qt::Key_End);
    QApplication::processEvents();
    QCOMPARE(v->value(), v->maximum());
    QCOMPARE(h->value(), side);
}

/** Answer the dialogs the code under test is about to open, in order. An
    answer to a list is the first item starting with it ("#N" picks the Nth);
    to a text box, the text itself; "<cancel>" cancels. Every list offered
    lands in @p lists, every message box's text in @p messages. */
class DialogAnswers : public QObject
{
public:
    DialogAnswers(const QStringList &answers) : m_answers(answers)
    {
        m_timer.setInterval(5);
        connect(&m_timer, &QTimer::timeout, this, [this]() { step(); });
        m_timer.start();
    }
    QList<QStringList> lists;
    QStringList preselected;    ///< what each list opened on
    QStringList messages;
    int left() const { return m_answers.count(); }

private:
    void step()
    {
        QWidget *w = modalOrFixtureEditor();
        if (w == nullptr)
            return;
        if (QMessageBox *mb = qobject_cast<QMessageBox *>(w))
        {
            messages << mb->text();
            mb->accept();
            return;
        }
        QInputDialog *d = qobject_cast<QInputDialog *>(w);
        if (d == nullptr || m_answers.isEmpty())
            return;
        const QString a = m_answers.takeFirst();
        const QStringList items = d->comboBoxItems();
        if (items.isEmpty() == false)
        {
            lists << items;
            preselected << d->textValue();
        }
        if (a == "<cancel>")
        {
            d->reject();
            return;
        }
        if (items.isEmpty() == false)
        {
            QString pick;
            if (a.startsWith('#'))
                pick = items.value(a.mid(1).toInt());
            else
                foreach (const QString &it, items)
                    if (pick.isEmpty() && it.startsWith(a))
                        pick = it;
            if (pick.isEmpty())
            {
                d->reject();
                return;
            }
            d->setTextValue(pick);
        }
        else
            d->setTextValue(a);
        d->accept();
    }
    QStringList m_answers;
    QTimer m_timer;
};

/** The four-port node, with universe 8 already sending to its second port. */
static IOPluginStub *nodeWithOnePortTaken(Doc *doc, ConnectionsTree &tree)
{
    IOPluginStub *stub = fourPortNode(doc);
    InputOutputMap *iom = doc->inputOutputMap();
    iom->setOutputPatch(7, stub->name(), "", 0, false, 0);
    tree.applyTarget(7, stub->name(), 0, "172.18.2.50", 1);
    return stub;
}

/* "when patching .. and target address comes up .. should be able to select
   an unused Artnet->DMX or other interface if they're visible". */
void ConnectionsTree_Test::targetPickerListsFreePortsFirst()
{
    ConnectionsTree tree(m_doc);
    IOPluginStub *stub = nodeWithOnePortTaken(m_doc, tree);
    InputOutputMap *iom = m_doc->inputOutputMap();
    // Declared by hand, with two ports; and one only a patch names.
    iom->addManualTarget(stub->name(), 0, "10.0.0.7");
    iom->addManualPort("10.0.0.7", 16);
    iom->addManualPort("10.0.0.7", 17);
    QVERIFY(iom->setOutputPatch(6, stub->name(), "", 0, false, 0));
    QVERIFY(tree.applyTarget(6, stub->name(), 0, "10.0.0.9", 5));

    const QList<ConnectionsTree::TargetPortChoice> c =
        tree.targetPortChoices(stub->name(), 0, 0);
    QStringList texts;
    foreach (const ConnectionsTree::TargetPortChoice &x, c)
        texts << x.text;
    QCOMPARE(texts, QStringList()
        << "Quad (172.18.2.50) — port 1 · universe 0:0:0 — free"
        << "Quad (172.18.2.50) — port 3 · universe 0:0:2 — free"
        << "Quad (172.18.2.50) — port 4 · universe 0:0:3 — free"
        << "10.0.0.7 — port 1 · universe 0:1:0 — free"
        << "10.0.0.7 — port 2 · universe 0:1:1 — free"
        << "Quad (172.18.2.50) — port 2 · universe 0:0:1 — used by 8: Universe 8"
        << "10.0.0.9 — universe 0:0:5 — used by 7: Universe 7");

    // Asked for universe 8 itself, its own port is not "used".
    bool ownFree = false;
    foreach (const ConnectionsTree::TargetPortChoice &x,
             tree.targetPortChoices(stub->name(), 0, 7))
        if (x.port == 1 && x.address == "172.18.2.50")
            ownFree = (x.owner == InputOutputMap::invalidUniverse());
    QVERIFY(ownFree);

    // Another line lists none of them.
    QVERIFY(tree.targetPortChoices(stub->name(), 1, 0).isEmpty());
}

void ConnectionsTree_Test::retargetOffersTheVisiblePortsWithTheCurrentOne()
{
    ConnectionsTree tree(m_doc);
    IOPluginStub *stub = nodeWithOnePortTaken(m_doc, tree);

    DialogAnswers answers(QStringList() << "#0" << "Quad (172.18.2.50) — port 4");
    tree.retargetPatch(7, stub->name(), 0);
    QCOMPARE(answers.left(), 0);
    QVERIFY(answers.lists.at(1).contains(
        "Quad (172.18.2.50) — port 2 · universe 0:0:1 — free  (current)"));
    QString a;
    quint32 p = 99;
    QVERIFY(tree.patchTarget(7, stub->name(), 0, a, p));
    QCOMPARE(p, quint32(3));
}

/* Branson, build 4910: "LEDs are not lighting on the PMJ still". On dink the
   show's U01 had had an APC40 with its feedback on another line (Network RTP
   Session 1); he patched the PMJ there and the feedback stayed behind, so
   every PMJ lamp went to the RTP session. A board patched onto a universe
   takes the feedback with it, to its own output of the same name; a
   feedback on another plugin is left. */
void ConnectionsTree_Test::aBoardPatchedWhereAnotherWasTakesItsLampsWithIt()
{
    IOPluginStub *stub = stubOf(m_doc);
    /* The MIDI plugin, as on dink: hardware lines that send feedback. (A
       plugin without them has no board to send lamps to: feedbackLineFor().) */
    stub->m_linesAreHardware = true;
    stub->m_hasFeedback = true;
    stub->m_lineNames = QStringList({ "APC40 mkII", "Network RTP Session 1", "OpenDeck | PMJ_BLACK_1" });
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setInputPatch(0, stub->name(), QString(), 0));
    QVERIFY(iom->setOutputPatch(0, stub->name(), QString(), 1, true));     // his file: feedback on the RTP line
    QCOMPARE(iom->partnerOutput(stub->name(), 2), 2);

    ConnectionsTree tree(m_doc);
    {
        // Patch universe 1 (the first in the list) to the PMJ, as he did.
        DialogAnswers answers(QStringList() << "#0");
        tree.patchUniverseTo(stub->name(), 2, false);
    }
    QCOMPARE(iom->inputPatch(0)->input(), quint32(2));
    QVERIFY(iom->feedbackPatch(0) != nullptr);
    QCOMPARE(iom->feedbackPatch(0)->output(), quint32(2));
    // A lamp sent on the universe reaches the PMJ, not the RTP session.
    stub->m_feedbackLines.clear();
    QVERIFY(iom->sendFeedBack(0, 5, 127, QVariant()));
    QCOMPARE(stub->m_feedbackLines, QList<quint32>({ 2u }));

    // No feedback at all: the board's own is patched with it.
    QVERIFY(iom->setOutputPatch(0, QString(), QString(), 0, true));
    {
        DialogAnswers answers(QStringList() << "#0");
        tree.patchUniverseTo(stub->name(), 0, false);
    }
    QVERIFY(iom->feedbackPatch(0) != nullptr && iom->feedbackPatch(0)->isPatched());
    QCOMPARE(iom->feedbackPatch(0)->output(), quint32(0));
}

static QTreeWidgetItem *rowNamed(QTreeWidget *tree, const QString &prefix)
{
    foreach (QTreeWidgetItem *it, allItems(tree))
        if (it->text(COL_NAME).startsWith(prefix))
            return it;
    return NULL;
}

/* "port 1..4" on the universe list, "0:0:1" on the device's port row and
   "port 2" for the same port on an unheard node: one name, three numbers.
   Now "port N" is the socket on the node as the node numbers it, and
   "universe n:s:u" is the Art-Net port-address -- everywhere. */
void ConnectionsTree_Test::portAndUniverseReadTheSameEverywhere()
{
    IOPluginStub *stub = stubOf(m_doc);
    stub->m_supportsTargets = true;
    // A node whose first and third sockets are inputs: its two outputs are
    // ports 2 and 4, listening to 0:0:5 and 0:0:6.
    QLCIOPlugin::Device node = makeDevice(0, "Duo", "172.18.2.70");
    node.portLabels << "0:0:5" << "0:0:6";
    node.portUniverses << 5 << 6;
    node.portNumbers << 2 << 4;
    stub->m_devices << node;
    InputOutputMap *iom = m_doc->inputOutputMap();
    while (iom->universesCount() < 4)
        iom->addUniverse();

    ConnectionsTree tree(m_doc);
    QVERIFY(iom->setOutputPatch(1, stub->name(), "", 0, false, 0));
    QVERIFY(tree.applyTarget(1, stub->name(), 0, "172.18.2.70", 6));
    QVERIFY(iom->setOutputPatch(2, stub->name(), "", 0, false, 0));
    QVERIFY(tree.applyTarget(2, stub->name(), 0, "172.18.2.80", 1));   // never heard
    tree.refresh();

    QTreeWidgetItem *heard = rowNamed(tree.m_tree, "port 4 → 2:");
    QVERIFY(heard != NULL);
    QVERIFY2(heard->text(COL_DETAIL).startsWith("universe 0:0:6"),
             qPrintable(heard->text(COL_DETAIL)));
    QVERIFY(rowNamed(tree.m_tree, "port 2") != NULL);     // the free one
    // Unheard: which socket is unknown, so none is made up.
    QVERIFY(rowNamed(tree.m_tree, "universe 0:0:1 → 3:") != NULL);
    QVERIFY(rowNamed(tree.m_tree, "port 2 → 3:") == NULL);

    tree.m_byUniverse->setChecked(true);
    tree.refresh();
    QTreeWidgetItem *u2 = universeRow(tree.m_tree, 1);
    QTreeWidgetItem *u3 = universeRow(tree.m_tree, 2);
    QVERIFY(u2 != NULL && u3 != NULL);
    QVERIFY2(u2->toolTip(COL_OUTPUT).contains("Duo (172.18.2.70) · port 4 · universe 0:0:6"),
             qPrintable(u2->toolTip(COL_OUTPUT)));
    QVERIFY2(u3->toolTip(COL_OUTPUT).contains("172.18.2.80 · universe 0:0:1"),
             qPrintable(u3->toolTip(COL_OUTPUT)));
    QVERIFY(u3->toolTip(COL_OUTPUT).contains("port") == false);
}

/* "Re-patching a universe that's already patched must ask for the network
   interface again (currently it reuses the old one) -- offer the interfaces
   with the current one preselected." */
void ConnectionsTree_Test::repatchAsksTheInterfaceAgain()
{
    IOPluginStub *stub = fourPortNode(m_doc);         // the node is on line 0
    InputOutputMap *iom = m_doc->inputOutputMap();
    ConnectionsTree tree(m_doc);
    QVERIFY(iom->setOutputPatch(6, stub->name(), "", 1, false, 0));
    QVERIFY(tree.applyTarget(6, stub->name(), 1, "10.0.0.1", 3));

    {
        DialogAnswers answers(QStringList() << "#0" << "Quad (172.18.2.50) — port 2");
        tree.retargetPatch(6, stub->name(), 1);
        QCOMPARE(answers.left(), 0);
        QCOMPARE(answers.lists.count(), 2);
        QCOMPARE(answers.preselected.first(), answers.lists.first().at(1));  // where it is
    }
    QCOMPARE(iom->universe(6)->outputPatch(0)->output(), quint32(0));
    QString a;
    quint32 p = 99;
    QVERIFY(tree.patchTarget(6, stub->name(), 0, a, p));
    QCOMPARE(a, QString("172.18.2.50"));
    QCOMPARE(p, quint32(1));

    // One undo step puts it back on its old interface and node.
    QVERIFY(iom->patchUndo()->undo());
    QCOMPARE(iom->universe(6)->outputPatch(0)->output(), quint32(1));
    QVERIFY(tree.patchTarget(6, stub->name(), 1, a, p));
    QCOMPARE(a, QString("10.0.0.1"));

    // Cancelling the interface question changes nothing.
    {
        DialogAnswers cancel(QStringList() << "<cancel>");
        tree.retargetPatch(6, stub->name(), 1);
    }
    QCOMPARE(iom->universe(6)->outputPatch(0)->output(), quint32(1));

    // Patching a selection asks too, opening on the line they are on.
    QVERIFY(iom->setOutputPatch(5, stub->name(), "", 1, false, 0));
    {
        DialogAnswers sel(QStringList() << "<cancel>");
        tree.patchSelectionTo(QList<quint32>() << 5 << 6);
        QCOMPARE(sel.lists.count(), 1);
        QCOMPARE(sel.preselected.first(), sel.lists.first().at(1));
    }

    // No window on the menu: the settings beside the list are the editor.
    showUniverseList(tree);
    const QStringList offered = contextMenuOn(tree, 6, QString());
    QVERIFY2(offered.contains("Edit Connection…") == false, qPrintable(offered.join(" | ")));
}

/* "By-universe and By-device views must agree": a node patched from the
   universe list must be findable, with every universe on it, in the device
   view -- heard from or not, and on every interface it is fed from -- and
   called the same thing in both. */
void ConnectionsTree_Test::bothViewsListTheSameTargets()
{
    IOPluginStub *stub = stubOf(m_doc);
    stub->m_supportsTargets = true;
    // One node that answers, by name; the rest never heard from.
    QLCIOPlugin::Device t1 = makeDevice(1, "T1 node", "172.18.2.60");
    t1.portLabels << "0:0:0" << "0:0:2";
    t1.portUniverses << 0 << 2;
    stub->m_devices << t1;
    InputOutputMap *iom = m_doc->inputOutputMap();
    while (iom->universesCount() < 10)
        iom->addUniverse();
    ConnectionsTree tree(m_doc);
    struct P { quint32 u; quint32 line; const char *addr; quint32 port; };
    const P ps[] = { {4, 1, "172.18.2.60", 0}, {5, 1, "172.16.2.60", 1},
                     {6, 1, "172.18.2.60", 2}, {7, 0, "172.18.2.60", 3},
                     {8, 1, "172.18.2.61", 0}, {9, 1, "172.18.2.61", 1},
                     {3, 1, "172.18.2.61", 2} };
    for (const P &p : ps)
    {
        QVERIFY(iom->setOutputPatch(p.u, stub->name(), "", p.line, false, 0));
        QVERIFY(tree.applyTarget(p.u, stub->name(), p.line, p.addr, p.port));
    }
    tree.resize(1000, 600);
    tree.show();
    tree.refresh();

    // Device view: universe -> "device label · via interface" it is filed under.
    QMap<quint32, QString> byDevice;
    foreach (QTreeWidgetItem *it, allItems(tree.m_tree))
    {
        const int k = it->data(COL_NAME, ROLE_KIND).toInt();
        const QVariant uv = it->data(COL_NAME, ROLE_UNIVERSE);
        if (uv.isValid() == false || (k != KIND_UNIVERSE && k != KIND_PORT))
            continue;
        QTreeWidgetItem *dev = it;
        while (dev != NULL && dev->data(COL_NAME, ROLE_KIND).toInt() != KIND_DEVICE)
            dev = dev->parent();
        QVERIFY2(dev != NULL, qPrintable(it->text(COL_NAME)));
        QTreeWidgetItem *line = dev->parent();
        QVERIFY(line != NULL);
        byDevice.insert(uv.toUInt(), QString("%1 · via %2").arg(dev->text(COL_NAME))
                                     .arg(line->data(COL_NAME, ROLE_LINENAME).toString()));
    }

    tree.m_byUniverse->setChecked(true);
    tree.refresh();
    QMap<quint32, QString> byUniverse;
    for (const P &p : ps)
    {
        QTreeWidgetItem *row = universeRow(tree.m_tree, p.u);
        QVERIFY(row != NULL);
        byUniverse.insert(p.u, row->toolTip(COL_OUTPUT));
    }

    QCOMPARE(byDevice.keys(), byUniverse.keys());   // the same set, both ways
    for (const P &p : ps)
    {
        const QString dev = byDevice.value(p.u);
        const QString name = dev.section(" · via ", 0, 0);
        const QString via = dev.section(" · via ", 1);
        QVERIFY2(byUniverse.value(p.u).contains(name + " · ")
                 && byUniverse.value(p.u).contains(" · via " + via),
                 qPrintable(QString("%1: device view %2, universe list %3")
                            .arg(p.u + 1).arg(dev).arg(byUniverse.value(p.u))));
    }
    QCOMPARE(byDevice.value(4).section(" · via ", 0, 0), QString("T1 node (172.18.2.60)"));
    QCOMPARE(byDevice.value(7).section(" · via ", 0, 0), QString("172.18.2.60"));  // line 0: unheard
}

/* A show patched to a network this machine is not on (a laptop away from the
   show VLAN): its patches are shown as kept, offline -- never as "not
   patched" -- and reconnect by themselves when the network appears. */
void ConnectionsTree_Test::offlinePatchesShowKeptNotUnpatched()
{
    IOPluginStub *stub = stubOf(m_doc);
    InputOutputMap *iom = m_doc->inputOutputMap();

    NetworkRoute::LocalAddress home;
    home.iface = "en0"; home.ip = QHostAddress("192.168.1.5"); home.prefix = 24;
    NetworkRoute::setResolverForTest(
        [home]() { return QList<NetworkRoute::LocalAddress>() << home; },
        [](const QHostAddress &) { return QHostAddress("192.168.1.5"); });
    stub->m_lineNames = QStringList() << "192.168.1.5";

    Universe::OfflinePatch out;
    out.tag = Universe::OutputPatchTag;
    out.plugin = stub->name();
    out.uid = "172.18.2.219";
    out.line = 1;
    out.params["outputIP"] = "172.18.2.60";
    out.params["outputUni"] = "0";
    iom->loadPatch(0, out);
    Universe::OfflinePatch in;
    in.tag = Universe::InputPatchTag;
    in.plugin = stub->name();
    in.uid = "172.18.2.219";
    in.line = 1;
    iom->loadPatch(1, in);
    QVERIFY(iom->outputPatch(0, 0)->isPending());
    QVERIFY(iom->inputPatch(1) == NULL);

    ConnectionsTree tree(m_doc);
    QVERIFY(rowsWithText(tree.m_tree, "not present — kept, will reconnect").isEmpty() == false);

    tree.m_byUniverse->setChecked(true);
    QTreeWidgetItem *u1 = tree.m_tree->topLevelItem(0);
    QVERIFY2(u1->toolTip(COL_OUTPUT).contains("no route (172.18.2.219 not present)"),
             qPrintable(u1->toolTip(COL_OUTPUT)));
    // Not reachable now: marked, never by colour alone.
    QVERIFY2(u1->text(COL_OUTPUT).startsWith(QString::fromUtf8("⚠ ")), qPrintable(u1->text(COL_OUTPUT)));
    QCOMPARE(u1->foreground(COL_OUTPUT).color(), QColor(220, 90, 90));
    QTreeWidgetItem *u2 = tree.m_tree->topLevelItem(1);
    // The input kept offline: in its own cell.
    QVERIFY2(u2->text(COL_INPUT).startsWith(QString::fromUtf8("⚠ ")), qPrintable(u2->text(COL_INPUT)));
    QVERIFY2(u2->toolTip(COL_INPUT).contains("\"172.18.2.219\" not present — kept"),
             qPrintable(u2->toolTip(COL_INPUT)));

    // The laptop joins the show network: both reconnect, no re-patching.
    NetworkRoute::LocalAddress show;
    show.iface = "en5"; show.ip = QHostAddress("172.18.2.157"); show.prefix = 24;
    NetworkRoute::setResolverForTest(
        [home, show]() { return QList<NetworkRoute::LocalAddress>() << home << show; },
        [](const QHostAddress &t) {
            return t.isInSubnet(QHostAddress("172.18.2.0"), 24) ? QHostAddress("172.18.2.157")
                                                                : QHostAddress("192.168.1.5");
        });
    stub->m_lineNames << "172.18.2.157";
    QCOMPARE(iom->retryOfflinePatches(), 2);
    QVERIFY(iom->inputPatch(1) != NULL);

    tree.m_byUniverse->setChecked(false);
    tree.m_byUniverse->setChecked(true);
    u1 = tree.m_tree->topLevelItem(0);
    QVERIFY2(u1->toolTip(COL_OUTPUT).contains("via en5 (172.18.2.157)"), qPrintable(u1->toolTip(COL_OUTPUT)));
    QVERIFY(u1->text(COL_OUTPUT).startsWith(QString::fromUtf8("⚠ ")) == false);
    QVERIFY(rowsWithText(tree.m_tree, "kept, will reconnect").isEmpty());

    NetworkRoute::setResolverForTest(nullptr, nullptr);
}

/* Answer the next modal message box with @p button. */
static void answerNextMessageBox(QMessageBox::StandardButton button)
{
    QTimer::singleShot(0, [button]() {
        QMessageBox *box = qobject_cast<QMessageBox *>(modalOrFixtureEditor());
        QVERIFY2(box != nullptr, "no message box came up");
        if (box != nullptr)
            box->button(button)->click();
    });
}

void ConnectionsTree_Test::cancelledUnpatchKeepsThePreviousUndoStep()
{
    IOPluginStub *stub = stubOf(m_doc);
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setInputPatch(0, stub->name(), QString(), 0));
    ControlMap *cm = m_doc->controlMap();
    cm->setBinding({ 0, 9, ControlMap::emergencyStop(), ControlMap::Toggle });
    auto restore = qScopeGuard([cm]() { cm->removeAll(); });

    ConnectionsTree tree(m_doc);
    // A real change the operator can still undo.
    iom->patchUndo()->capture(QList<quint32>() << 1, "repatch universe 2");
    QVERIFY(iom->patchUndo()->canUndo());

    answerNextMessageBox(QMessageBox::Cancel);
    tree.unpatchFromLine(0, stub->name(), 0, false);
    QVERIFY(iom->inputPatch(0) != nullptr);                     // nothing changed
    QCOMPARE(iom->patchUndo()->summary(), QString("repatch universe 2"));

    // With nothing on it to warn about, the unpatch is its own undo step.
    cm->removeAll();
    tree.unpatchFromLine(0, stub->name(), 0, false);
    // Unpatched by name: a patch with no plugin, or none at all.
    QVERIFY(iom->inputPatch(0) == nullptr || iom->inputPatch(0)->plugin() == nullptr);
    QCOMPARE(iom->patchUndo()->summary(), QString("unpatch universe 1"));
}

void ConnectionsTree_Test::ctrlNAddsAndCtrlDDeletesAUniverseAndUndoPutsItBack()
{
    InputOutputMap *io = m_doc->inputOutputMap();
    InputOutputManager mgr(nullptr, m_doc);
    QAction *add = mgr.m_addUniverseAction;
    QAction *del = mgr.m_deleteUniverseAction;
    QAction *undo = mgr.m_undoPatchAction;
    QVERIFY(add != nullptr && del != nullptr && undo != nullptr);
    QCOMPARE(add->shortcut(), QKeySequence(Qt::CTRL | Qt::Key_N));
    // Delete / Backspace in the list now (EditKeys); Cmd/Ctrl+D is Duplicate, so
    // none here (decided: a universe is not duplicated; can change).
    QVERIFY(del->shortcut().isEmpty());
    QCOMPARE(undo->shortcut(), QKeySequence(QKeySequence::Undo));
    // Connections' own: not the window's New / Dump DMX.
    // (Shown beside Add Universe; the key is App's, App::newThing().)
    QCOMPARE(add->shortcutContext(), Qt::WidgetShortcut);
    QCOMPARE(undo->shortcutContext(), Qt::WidgetWithChildrenShortcut);

    const quint32 before = io->universesCount();
    QVERIFY(before > 0);
    QCOMPARE(quint32(mgr.m_list->count()), before);
    QVERIFY(!undo->isEnabled());

    // Ctrl+N: one more, listed.
    add->trigger();
    QCOMPARE(io->universesCount(), before + 1);
    QCOMPARE(quint32(mgr.m_list->count()), before + 1);
    QVERIFY(m_doc->isModified());
    QVERIFY(undo->isEnabled());

    // Undo: gone again.
    answerNextMessageBox(QMessageBox::Yes);
    undo->trigger();
    QCOMPARE(io->universesCount(), before);
    QCOMPARE(quint32(mgr.m_list->count()), before);

    // Ctrl+D deletes only the last universe: offered there, not elsewhere.
    add->trigger();
    QCOMPARE(io->universesCount(), before + 1);
    mgr.m_list->setCurrentRow(0);
    QVERIFY(!del->isEnabled());
    mgr.m_list->setCurrentRow(int(before));
    QVERIFY(del->isEnabled());
    const quint32 lastId = io->getUniverseID(int(before));
    answerNextMessageBox(QMessageBox::No);
    del->trigger();
    QCOMPARE(io->universesCount(), before + 1);
    // The Delete key asks too, and does it on Yes; Ctrl+D does nothing.
    mgr.m_list->setFocus();
    QTest::keyClick(mgr.m_list, Qt::Key_D, Qt::ControlModifier);
    QCOMPARE(io->universesCount(), before + 1);
    answerNextMessageBox(QMessageBox::Yes);
    QTest::keyClick(mgr.m_list, Qt::Key_Delete);
    QCOMPARE(io->universesCount(), before);
    QCOMPARE(quint32(mgr.m_list->count()), before);

    // Undo: back, with the same id.
    QVERIFY(undo->isEnabled());
    answerNextMessageBox(QMessageBox::Yes);
    undo->trigger();
    QCOMPARE(io->universesCount(), before + 1);
    QCOMPARE(quint32(mgr.m_list->count()), before + 1);
    QCOMPARE(io->getUniverseID(int(before)), lastId);

    // Undo asked and declined: nothing changes.
    mgr.m_list->setCurrentRow(int(before));
    answerNextMessageBox(QMessageBox::Yes);
    del->trigger();
    QCOMPARE(io->universesCount(), before);
    answerNextMessageBox(QMessageBox::No);
    undo->trigger();
    QCOMPARE(io->universesCount(), before);
}


/****************************************************************************
 * One connection window
 ****************************************************************************/

namespace
{
/* The connection window the next call opens: what it was opened on, then
   Cancel -- a test never waits on a modal. */
struct EditorSpy
{
    quint32 universe = 0xFFFFFFFF;
    QString protocol;
    int opened = 0;
    QTimer timer;
    EditorSpy()
    {
        timer.setInterval(10);
        QObject::connect(&timer, &QTimer::timeout, [this]() {
            ConnectionEditor *ed = qobject_cast<ConnectionEditor *>(modalOrFixtureEditor());
            if (ed == NULL)
                return;
            ++opened;
            universe = ed->universe();
            protocol = ed->m_protocolCombo->currentData().toString();
            ed->reject();
        });
        timer.start();
    }
};

/* A double-click as a hand makes one: press, release, then the second press
   arriving as the double-click, and its release -- sent straight to the
   list, so nothing in between makes a second double-click of it. */
bool doubleClickRow(ConnectionsTree &tree, QTreeWidgetItem *row)
{
    /* On screen first: laid out, scrolled to, and really the row under
       the point clicked -- a runner's offscreen screen lays the list out
       later than a desktop's. */
    tree.m_tree->scrollToItem(row);
    QApplication::processEvents();
    tree.m_tree->doItemsLayout();
    QWidget *vp = tree.m_tree->viewport();
    const QPoint at = tree.m_tree->visualRect(tree.m_tree->indexFromItem(row, COL_NAME)).center();
    if (tree.m_tree->itemAt(at) != row)
    {
        qWarning() << "row" << row->text(0) << "is not under" << at
                   << tree.m_tree->visualItemRect(row) << vp->size();
        return false;
    }
    const QPointF global = vp->mapToGlobal(QPointF(at));
    auto send = [vp, at, global](QEvent::Type type, Qt::MouseButtons held) {
        QMouseEvent ev(type, QPointF(at), global, Qt::LeftButton, held, Qt::NoModifier);
        QApplication::sendEvent(vp, &ev);
    };
    send(QEvent::MouseButtonPress, Qt::LeftButton);
    send(QEvent::MouseButtonRelease, Qt::NoButton);
    send(QEvent::MouseButtonPress, Qt::LeftButton);
    send(QEvent::MouseButtonDblClick, Qt::LeftButton);
    send(QEvent::MouseButtonRelease, Qt::NoButton);
    QApplication::processEvents();
    return true;
}

QString settingsPage(ConnectionEditor &ed)
{
    return ed.m_settings->currentWidget() != NULL ? ed.m_settings->currentWidget()->objectName()
                                                  : QString();
}

void pickProtocol(ConnectionEditor &ed, const QString &name)
{
    const int i = ed.m_protocolCombo->findData(name);
    QVERIFY2(i >= 0, qPrintable(name));
    ed.m_protocolCombo->setCurrentIndex(i);
}
}

/* "do not need to pop a window on double click of a universe if we have an
   editing window right there anyway": the settings beside the list are the
   universe's editor. A double-click selects the row (its settings show) and
   edits the cell under it in place -- the name is renamed -- never a window. */
void ConnectionsTree_Test::doubleClickingAUniverseOpensNoWindow()
{
    IOPluginStub *stub = fourPortNode(m_doc);
    stub->m_nameOverride = "ArtNet";
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setOutputPatch(2, stub->name(), "", 0, false, 0));
    ConnectionsTree tree(m_doc);
    showUniverseList(tree);
    /* The five-second rebuild replaces every row: on a slow runner it fired
       between finding a row and clicking it, and the click landed on a row
       that was no longer there (or collapsed). Not what this tests. */
    tree.m_refreshTimer->stop();

    auto nameEditor = [&tree]() -> QLineEdit * {
        foreach (QLineEdit *e, tree.m_tree->viewport()->findChildren<QLineEdit *>())
            if (e->isVisible())
                return e;
        return nullptr;
    };

    // A patched universe and an unpatched one: no window; its settings show
    // beside the list, and its name is being edited in place.
    foreach (quint32 id, QList<quint32>() << 2 << 5)
    {
        EditorSpy spy;
        QTreeWidgetItem *row = universeRow(tree.m_tree, id);
        QVERIFY(row != NULL);
        QVERIFY(doubleClickRow(tree, row));
        QCOMPARE(spy.opened, 0);
        QCOMPARE(tree.m_paneStack->currentWidget(), static_cast<QWidget *>(tree.m_connPane));
        QCOMPARE(tree.m_connPane->universe(), id);
        QTRY_VERIFY(nameEditor() != nullptr);
        QVERIFY2(nameEditor()->text().startsWith(QString("%1:").arg(id + 1)),
                 qPrintable(nameEditor()->text()));
        QTest::keyClick(nameEditor(), Qt::Key_Escape);      // left as it was
        QTRY_VERIFY(nameEditor() == nullptr);
    }
    QCOMPARE(iom->universe(2)->name(), QString("Universe 3"));

    // On a cell nothing edits in place (Carries): nothing at all.
    {
        EditorSpy spy;
        tree.slotItemDoubleClicked(universeRow(tree.m_tree, 2), COL_CARRIES);
        QApplication::processEvents();
        QCOMPARE(spy.opened, 0);
        QVERIFY(nameEditor() == nullptr);
    }

    // And in the wiring view, the universe row under its output: no window.
    tree.m_byUniverse->setChecked(false);
    tree.refresh();
    QApplication::processEvents();
    QTreeWidgetItem *wired = NULL;
    foreach (QTreeWidgetItem *it, itemsOfKind(tree.m_tree, KIND_UNIVERSE))
        if (wired == NULL && it->data(COL_NAME, ROLE_UNIVERSE).toUInt() == 2
                && it->data(COL_NAME, ROLE_OUTPUT).toBool())
            wired = it;
    QVERIFY(wired != NULL);
    {
        EditorSpy spy;
        tree.slotItemDoubleClicked(wired, COL_DETAIL);
        QApplication::processEvents();
        QCOMPARE(spy.opened, 0);
    }
}

/* "Extend the output to include the universe" and "change WLED (JSON over
   WiFi) to WLED: {mac addr} or {IP} once known": one cell, the whole
   destination, as each protocol names it. */
void ConnectionsTree_Test::byUniverseOutputSaysWhereEachProtocolGoes()
{
    IOPluginStub *stub = stubOf(m_doc);
    InputOutputMap *iom = m_doc->inputOutputMap();
    while (iom->universesCount() < 4)
        iom->addUniverse();
    auto outputOf = [this](quint32 id) {
        ConnectionsTree tree(m_doc);
        tree.m_showUnused->setChecked(true);
        tree.m_byUniverse->setChecked(true);
        tree.refresh();
        QTreeWidgetItem *row = universeRow(tree.m_tree, id);
        return row != NULL ? row->text(COL_OUTPUT) : QString("<no row>");
    };

    // sACN: its universe number.
    stub->m_nameOverride = "E1.31";
    QVERIFY(iom->setOutputPatch(0, stub->name(), "", 0, false, 0));
    iom->universe(0)->outputPatch(0)->setPluginParameter("universe", 7);
    QCOMPARE(outputOf(0), QString("multicast"));

    // A USB widget: the interface is the device; no universe of its own.
    stub->m_nameOverride = "DMX USB";
    QVERIFY(iom->setOutputPatch(2, stub->name(), "", 1, false, 0));
    QCOMPARE(outputOf(2), stub->outputs().at(1));

    // WLED: by the lantern, never the plugin's one interface.
    stub->m_nameOverride = "WLED";
    QVERIFY(iom->setOutputPatch(1, stub->name(), "", 0, false, 0));
    QCOMPARE(outputOf(1), QString("no device yet"));             // nothing known yet
    iom->universe(1)->outputPatch(0)->setPluginParameter("outputIP", "172.18.2.50");
    QCOMPARE(outputOf(1), QString("172.18.2.50"));              // its IP
    Fixture *fx = new Fixture(m_doc);
    fx->setChannels(15);
    fx->setUniverse(1);
    fx->setAddress(0);
    fx->setIPAddress("172.18.2.50");
    fx->setMacAddress("e08cfef992e0");
    QVERIFY(m_doc->addFixture(fx));
    QCOMPARE(outputOf(1), QString("e0:8c:fe:f9:92:e0"));        // its MAC, once known
    QVERIFY(outputOf(1).contains("JSON") == false);
}

/* Bench M10 ("an output column that denotes protocol .. and a Target
   column that denotes what .. A for artnet and an IP .. or U for usb and a
   device"): P is the protocol's one letter, Target only where it goes, U
   the far end's universe -- never all of it run together in one cell. */
void ConnectionsTree_Test::targetSaysOnlyWhereItGoes()
{
    IOPluginStub *stub = stubOf(m_doc);
    InputOutputMap *iom = m_doc->inputOutputMap();
    auto rowOf = [this](ConnectionsTree &tree, quint32 id) {
        showUniverseList(tree);
        tree.m_refreshTimer->stop();
        tree.refresh();
        return universeRow(tree.m_tree, id);
    };
    struct Case { const char *plugin; const char *letter; };
    const Case cases[] = {
        { "ArtNet", "A" }, { "E1.31", "S" }, { "WLED", "W" },
        { "DMX USB", "U" }, { "uDMX", "U" }, { "Peperoni", "U" }, { "Velleman", "U" },
        { "MIDI", "M" }, { "OSC", "O" }, { "OLA", "L" }, { "Loopback", "B" },
    };
    for (const Case &c : cases)
    {
        stub->m_nameOverride = c.plugin;
        QVERIFY(iom->setOutputPatch(0, stub->name(), "", 1, false, 0));
        ConnectionsTree tree(m_doc);
        QTreeWidgetItem *row = rowOf(tree, 0);
        QVERIFY2(row != nullptr, c.plugin);
        QVERIFY2(row->text(COL_PROTO) == QString(c.letter),
                 qPrintable(QString("%1: P %2").arg(c.plugin, row->text(COL_PROTO))));
        QVERIFY2(row->toolTip(COL_PROTO).contains(c.plugin == QString("E1.31") ? "sACN" : c.plugin),
                 qPrintable(row->toolTip(COL_PROTO)));
        // Target never repeats the protocol P already says.
        QVERIFY2(row->text(COL_OUTPUT).startsWith(c.plugin) == false,
                 qPrintable(QString("%1: Target %2").arg(c.plugin, row->text(COL_OUTPUT))));
        QVERIFY2(row->text(COL_OUTPUT).contains(QRegularExpression(" U[0-9]")) == false,
                 qPrintable(row->text(COL_OUTPUT)));
    }

    // A USB interface: Target is the device itself, the line's name.
    stub->m_nameOverride = "DMX USB";
    QVERIFY(iom->setOutputPatch(0, stub->name(), "", 2, false, 0));
    {
        ConnectionsTree tree(m_doc);
        QTreeWidgetItem *row = rowOf(tree, 0);
        QVERIFY(row != nullptr);
        QCOMPARE(row->text(COL_PROTO), QString("U"));
        QCOMPARE(row->text(COL_OUTPUT), stub->outputs().at(2));
        QCOMPARE(row->text(COL_U), QString());
    }

    // Not patched: no letter, Target says so.
    while (iom->universesCount() < 2)
        iom->addUniverse();
    {
        ConnectionsTree tree(m_doc);
        tree.m_showUnused->setChecked(true);
        QTreeWidgetItem *row = rowOf(tree, 1);
        QVERIFY(row != nullptr);
        QCOMPARE(row->text(COL_PROTO), QString());
        QCOMPARE(row->text(COL_OUTPUT), QString("not patched"));
    }
}

/* Bench M10: "double clicking to edit doesn't look right" -- the Output
   cell read "ArtNet 172.18.2.61 U0" and opened a list of protocols. Each
   cell now edits what it shows, in the cell: P the protocols by letter,
   Target the IP (Art-Net, sACN, WLED) or the device (USB, MIDI). */
void ConnectionsTree_Test::doubleClickEditsWhatTheCellShows()
{
    IOPluginStub *stub = stubOf(m_doc);
    InputOutputMap *iom = m_doc->inputOutputMap();
    while (iom->universesCount() < 2)
        iom->addUniverse();

    // USB: Target lists the devices, at the one patched; picking another moves it.
    stub->m_nameOverride = "DMX USB";
    QVERIFY(iom->setOutputPatch(0, stub->name(), "", 1, false, 0));
    {
        ConnectionsTree tree(m_doc);
        showUniverseList(tree);
        tree.m_refreshTimer->stop();
        tree.refresh();
        QTreeWidgetItem *row = universeRow(tree.m_tree, 0);
        QVERIFY(row != nullptr);
        QVERIFY(tree.isGridCell(tree.m_tree->indexFromItem(row, COL_OUTPUT)));
        QWidget holder;
        QComboBox *devices = qobject_cast<QComboBox *>(
            tree.createCellEditor(&holder, tree.m_tree->indexFromItem(row, COL_OUTPUT)));
        QVERIFY(devices != nullptr);
        QCOMPARE(devices->count(), stub->outputs().count());
        QCOMPARE(devices->currentIndex(), 1);
        QVERIFY2(devices->currentText().contains(stub->outputs().at(1)), qPrintable(devices->currentText()));
        // P: the protocols, each by its letter and name.
        QComboBox *protocols = qobject_cast<QComboBox *>(
            tree.createCellEditor(&holder, tree.m_tree->indexFromItem(row, COL_PROTO)));
        QVERIFY(protocols != nullptr);
        QCOMPARE(protocols->currentData().toString(), QString("DMX USB"));
        QCOMPARE(protocols->currentText(), QString("U  DMX USB"));
        QString err;
        QVERIFY2(tree.commitCell(0, COL_OUTPUT, "2", &err), qPrintable(err));
        QCOMPARE(iom->universe(0)->outputPatch(0)->output(), quint32(2));
        QCOMPARE(universeRow(tree.m_tree, 0)->text(COL_OUTPUT), stub->outputs().at(2));
    }

    // WLED: Target is the primary lantern's IP, typed in the cell -- no
    // discovery needed (bench M10: "the host may not be on that network or
    // device not up while programming"); its backups are kept.
    stub->m_nameOverride = "WLED";
    stub->m_supportsTargets = true;
    QVERIFY(iom->setOutputPatch(1, stub->name(), "", 0, false, 0));
    OutputPatch *wled = iom->universe(1)->outputPatch(0);
    wled->setPluginParameter("outputIP", "172.18.2.187");
    wled->setPluginParameter("outputIP2", "172.18.2.188");
    {
        ConnectionsTree tree(m_doc);
        showUniverseList(tree);
        tree.m_refreshTimer->stop();
        tree.refresh();
        QTreeWidgetItem *row = universeRow(tree.m_tree, 1);
        QVERIFY(row != nullptr);
        QCOMPARE(row->text(COL_PROTO), QString("W"));
        QVERIFY(tree.isGridCell(tree.m_tree->indexFromItem(row, COL_OUTPUT)));
        QWidget holder;
        QLineEdit *edit = qobject_cast<QLineEdit *>(
            tree.createCellEditor(&holder, tree.m_tree->indexFromItem(row, COL_OUTPUT)));
        QVERIFY(edit != nullptr);
        QCOMPARE(edit->text(), QString("172.18.2.187"));
        // A lantern nothing has heard (192.0.2.x answers nobody): kept as typed.
        QString err;
        QVERIFY2(tree.commitCell(1, COL_OUTPUT, "192.0.2.41", &err), qPrintable(err));
        const QMap<QString, QVariant> pp = iom->universe(1)->outputPatch(0)->getPluginParameters();
        QCOMPARE(pp.value("outputIP").toString(), QString("192.0.2.41"));
        QCOMPARE(pp.value("outputIP2").toString(), QString("172.18.2.188"));   // the backup stays
        QVERIFY2(universeRow(tree.m_tree, 1)->text(COL_OUTPUT).contains("192.0.2.41"),
                 qPrintable(universeRow(tree.m_tree, 1)->text(COL_OUTPUT)));
        // One step back puts the old address back.
        QVERIFY(iom->patchUndo()->undo());
        QCOMPARE(iom->universe(1)->outputPatch(0)->getPluginParameters().value("outputIP").toString(),
                 QString("172.18.2.187"));
        // Not an address: said, nothing changed.
        QVERIFY(tree.commitCell(1, COL_OUTPUT, "not an ip!", &err) == false);
        QVERIFY2(err.contains("not an address"), qPrintable(err));
        QCOMPARE(iom->universe(1)->outputPatch(0)->getPluginParameters().value("outputIP").toString(),
                 QString("172.18.2.187"));
    }
}

/* A column set saved before P and Target keeps what it chose of the input
   side; U comes in (Target no longer says it), the lone Mode letter that
   read as a protocol goes, and IP is Target. */
void ConnectionsTree_Test::columnsSavedBeforeTargetKeepTheirInputSide()
{
    QSettings().setValue(QStringLiteral("connections/universeColumns"),
                         QStringList() << "output" << "ip" << "mode" << "input" << "feedback");
    ConnectionsTree tree(m_doc);
    tree.m_byUniverse->setChecked(true);
    QVERIFY(tree.m_tree->isColumnHidden(COL_PROTO) == false);
    QVERIFY(tree.m_tree->isColumnHidden(COL_OUTPUT) == false);
    QVERIFY(tree.m_tree->isColumnHidden(COL_U) == false);
    QVERIFY(tree.m_tree->isColumnHidden(COL_IP));
    QVERIFY(tree.m_tree->isColumnHidden(COL_MODE));
    QVERIFY(tree.m_tree->isColumnHidden(COL_INPUT) == false);
    QVERIFY(tree.m_tree->isColumnHidden(COL_FEEDBACK) == false);
    QVERIFY(tree.m_tree->isColumnHidden(COL_PT));
    QCOMPARE(tree.m_tree->headerItem()->text(COL_OUTPUT), QString("Target"));
    QCOMPARE(tree.m_tree->headerItem()->text(COL_PROTO), QString("P"));
    // A choice made now is kept under its own name; the old set is left alone.
    tree.setUniverseColumnShown(QStringLiteral("mode"), true);
    QVERIFY(tree.m_tree->isColumnHidden(COL_MODE) == false);
    QVERIFY(QSettings().value(QStringLiteral("connections/universeColumns2")).toStringList().contains("mode"));
    QVERIFY(QSettings().value(QStringLiteral("connections/universeColumns")).toStringList().contains("ip"));
}

/* "when patching WLED .. it says unpatched even tho it is pointing to the
   right IP": the IP was right, the device was never set up. Patching sets
   it up now (WledConfigCheck_Test covers the device side); when it cannot
   be, the universe says so in words, in the trouble colour, on its Output
   cell and in the pane beside it -- never a bare WLED beside a right IP. */
void ConnectionsTree_Test::aWledNotSetUpSaysWhyOnItsUniverse()
{
    IOPluginStub *stub = stubOf(m_doc);
    stub->m_nameOverride = "WLED";
    stub->m_supportsTargets = true;
    InputOutputMap *iom = m_doc->inputOutputMap();
    while (iom->universesCount() < 2)
        iom->addUniverse();
    QVERIFY(iom->setOutputPatch(1, stub->name(), "", 0, false, 0));
    iom->universe(1)->outputPatch(0)->setPluginParameter("outputIP", "172.18.2.187");
    WledConfigCheck check(m_doc);
    ConnectionsTree tree(m_doc);
    showUniverseList(tree);
    tree.m_refreshTimer->stop();

    // Set up: nothing in red.
    check.noteWrite("172.18.2.187", "Set up WLED 172.18.2.187 for this show: Name: Staff.", false);
    QTreeWidgetItem *row = universeRow(tree.m_tree, 1);
    QVERIFY(row != NULL);
    QCOMPARE(row->text(COL_OUTPUT), QString("172.18.2.187"));
    QCOMPARE(row->text(COL_PROTO), QString("W"));
    QVERIFY(row->foreground(COL_OUTPUT).color() != QColor(220, 90, 90));

    // Not set up: the row says why (refreshed by itself), and so does the pane.
    const QString why("WLED 172.18.2.187 was not set up: it did not answer (Connection refused).");
    check.noteWrite("172.18.2.187", why, false, true);
    row = universeRow(tree.m_tree, 1);
    QVERIFY2(row->text(COL_OUTPUT).startsWith(QString::fromUtf8("⚠ 172.18.2.187")),
             qPrintable(row->text(COL_OUTPUT)));
    QCOMPARE(row->foreground(COL_OUTPUT).color(), QColor(220, 90, 90));
    QVERIFY2(row->toolTip(COL_OUTPUT).contains(why), qPrintable(row->toolTip(COL_OUTPUT)));
    clickUniverse(tree, 1);
    QCOMPARE(tree.m_connPane->universe(), quint32(1));
    tree.m_connPane->updateWledStatus();
    QVERIFY(tree.m_connPane->m_wledStatus->isVisibleTo(tree.m_connPane));
    QVERIFY2(tree.m_connPane->m_wledStatus->text().contains(why),
             qPrintable(tree.m_connPane->m_wledStatus->text()));
}

/* "in the address usage part of a U view .. it should show addresses or at
   least show the address of the moused over block": the header line says
   where the pointer is, at once; a resting pointer gets it as a tooltip;
   the rows are labelled with the address they start at. */
void ConnectionsTree_Test::theUniverseGridSaysTheAddressUnderThePointer()
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    Fixture *fx = new Fixture(m_doc);
    fx->setName("Front Wash 3");
    fx->setChannels(16);
    fx->setUniverse(0);
    fx->setAddress(120);                    // 121-136
    QVERIFY(m_doc->addFixture(fx));
    Q_UNUSED(iom);

    UniverseOutputView view(m_doc);
    view.setUniverse(0);
    view.fitWidth(UniverseOutputView::widthFor(16));
    view.resize(view.sizeHint());
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QLabel *header = view.findChild<QLabel *>();
    QVERIFY(header != nullptr);
    const QString own = header->text();

    auto hover = [&view](int ch) {
        const QPoint at = view.cellRect(ch).center();
        QMouseEvent move(QEvent::MouseMove, QPointF(at), view.mapToGlobal(QPointF(at)),
                         Qt::NoButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(&view, &move);
    };

    // A used cell: its address, whose, the range, which channel.
    hover(123);
    QCOMPARE(view.hovered(), 123);
    QVERIFY2(header->text().startsWith("124 · Front Wash 3 (121-136) · ch 4"), qPrintable(header->text()));
    // A free one: the free run it sits in.
    hover(0);
    QCOMPARE(header->text(), QString("1 · free 1-120, 120 channels"));
    hover(511);
    QCOMPARE(header->text(), QString("512 · free 137-512, 376 channels"));
    // Left: the header's own line again.
    QEvent leave(QEvent::Leave);
    QApplication::sendEvent(&view, &leave);
    QCOMPARE(header->text(), own);
    QCOMPARE(view.hovered(), -1);

    // A resting pointer: the same, with what it sends.
    {
        const QPoint at = view.cellRect(120).center();
        QHelpEvent help(QEvent::ToolTip, at, view.mapToGlobal(at));
        QApplication::sendEvent(&view, &help);
        QTRY_VERIFY(QToolTip::text().isEmpty() == false);
        QVERIFY2(QToolTip::text().startsWith("121 · Front Wash 3 (121-136) · ch 1"),
                 qPrintable(QToolTip::text()));
        QToolTip::hideText();
    }

    // Row labels: the row's first address, from the live column count.
    QCOMPARE(view.rowStart(0), 1);
    QCOMPARE(view.rowStart(1), 17);
    QCOMPARE(view.rowStart(7), 113);
    view.fitWidth(UniverseOutputView::widthFor(8));
    QCOMPARE(view.columns(), 8);
    QCOMPARE(view.rowStart(1), 9);
    QCOMPARE(view.rowStart(15), 121);
    // ... and the cell under the pointer after the change.
    hover(121);
    QCOMPARE(view.hovered(), 121);
    QVERIFY2(view.describe(121).startsWith("122 · Front Wash 3 (121-136) · ch 2"),
             qPrintable(view.describe(121)));
    QVERIFY2(header->text().startsWith("122 · Front Wash"), qPrintable(header->text()));
}

/* A fixture with one channel of each kind the map colours: Red, Dimmer,
   Pan, Tilt, in a mode called "Basic". */
static Fixture *kindsFixture(Doc *doc, quint32 address)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Map");
    def->setModel("Kinds");
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("Basic");
    const struct { const char *name; QLCChannel::Preset preset; } ch[] = {
        { "Red", QLCChannel::IntensityRed }, { "Dimmer", QLCChannel::IntensityDimmer },
        { "Pan", QLCChannel::PositionPan }, { "Tilt", QLCChannel::PositionTilt } };
    for (int i = 0; i < 4; i++)
    {
        QLCChannel *c = new QLCChannel();
        c->setName(ch[i].name);
        c->setPreset(ch[i].preset);
        def->addChannel(c);
        mode->insertChannel(c, i);
    }
    def->addMode(mode);
    if (!doc->fixtureDefCache()->addFixtureDef(def))
    {
        delete def;
        return nullptr;
    }
    Fixture *f = new Fixture(doc);
    f->setName("Kinds 1");
    f->setFixtureDefinition(def, mode);
    f->setUniverse(0);
    f->setAddress(address);
    if (!doc->addFixture(f))
    {
        delete f;
        return nullptr;
    }
    return f;
}

/* The map says what each block is: red dull at 0 and bright at 255, a grey
   dimmer, a pan arrow moving left to right and a tilt arrow up, nothing in
   an unpatched block, and a legend; read from pixels, as the operator sees
   them. */
void ConnectionsTree_Test::theMapColoursChannelsByKindAndValue()
{
    QVERIFY(kindsFixture(m_doc, 0) != nullptr);          // channels 1-4
    UniverseOutputView view(m_doc);
    view.setUniverse(0);
    view.fitWidth(UniverseOutputView::widthFor(16));
    view.resize(view.sizeHint());
    auto shot = [&](uchar red, uchar dim, uchar pan, uchar tilt) {
        QByteArray data(512, char(0));
        data[0] = char(red); data[1] = char(dim); data[2] = char(pan); data[3] = char(tilt);
        view.slotUniverseWritten(0, data);
        return view.grab().toImage();
    };
    // Mid-right of a cell: clear of the channel number and the value.
    auto probe = [&](const QImage &img, int ch) {
        const QRect c = view.cellRect(ch);
        return QColor(img.pixel(c.right() - 3, c.top() + c.height() / 2));
    };
    const QImage low = shot(0, 0, 0, 0);
    const QImage high = shot(255, 255, 255, 255);

    // Red: dull but red at 0, bright at 255.
    const QColor r0 = probe(low, 0), r255 = probe(high, 0);
    QVERIFY2(r255.lightness() > r0.lightness() + 40, qPrintable(r0.name() + " -> " + r255.name()));
    QVERIFY2(r255.red() > 200 && r255.green() < 80 && r255.blue() < 80, qPrintable(r255.name()));
    QVERIFY(r0.red() > r0.green());
    // Dimmer: a grey ramp.
    const QColor d0 = probe(low, 1), d255 = probe(high, 1);
    QVERIFY(d0.red() == d0.green() && d0.green() == d0.blue());
    QVERIFY(d255.red() == d255.green() && d255.green() == d255.blue());
    QVERIFY(d255.red() > d0.red() + 100);
    // Unpatched: plain.
    QCOMPARE(probe(low, 100).name(), QString("#22242a"));
    QCOMPARE(probe(high, 100).name(), QString("#22242a"));

    // The arrows: where the arrow-coloured pixels are, in the pan and tilt cells.
    auto centroid = [&](const QImage &img, int ch) {
        const QRect c = view.cellRect(ch);
        double sx = 0, sy = 0;
        int n = 0;
        for (int y = c.top(); y <= c.bottom(); ++y)
            for (int x = c.left(); x <= c.right(); ++x)
            {
                const QColor px(img.pixel(x, y));
                if (qAbs(px.red() - 120) < 30 && qAbs(px.green() - 200) < 30 && px.blue() > 220)
                {
                    sx += x; sy += y; ++n;
                }
            }
        return n > 0 ? QPointF(sx / n - c.left(), sy / n - c.top()) : QPointF(-1, -1);
    };
    const QImage panLow = shot(0, 0, 0, 128), panHigh = shot(0, 0, 255, 128);
    QVERIFY(centroid(panLow, 2).x() >= 0 && centroid(panHigh, 2).x() >= 0);
    QVERIFY2(centroid(panHigh, 2).x() > centroid(panLow, 2).x() + 8,
             qPrintable(QString("%1 -> %2").arg(centroid(panLow, 2).x()).arg(centroid(panHigh, 2).x())));
    // Tilt: higher on the block for a higher value (the tilt cell is mostly clear of the number).
    const QImage tiltLow = shot(0, 0, 128, 0), tiltHigh = shot(0, 0, 128, 255);
    QVERIFY(centroid(tiltLow, 3).y() >= 0 && centroid(tiltHigh, 3).y() >= 0);
    QVERIFY2(centroid(tiltHigh, 3).y() < centroid(tiltLow, 3).y() - 8,
             qPrintable(QString("%1 -> %2").arg(centroid(tiltLow, 3).y()).arg(centroid(tiltHigh, 3).y())));


    // The legend under the grid: a bright red swatch below the last row.
    bool legend = false;
    for (int y = high.height() - 70; y < high.height() && !legend; ++y)
        for (int x = 0; x < high.width(); ++x)
            if (QColor(high.pixel(x, y)) == UniverseOutputView::fillFor(UniverseOutputView::Red, 255))
            {
                legend = true;
                break;
            }
    QVERIFY(legend);
}

/* Test on the map: a click or drag sets a channel, the banner and button say
   so, Operate refuses it with a reason, leaving the tab lets go. */
void ConnectionsTree_Test::testModeSetsChannelsFromTheMap()
{
    IOPluginStub *stub = stubOf(m_doc);
    QVERIFY(m_doc->inputOutputMap()->setOutputPatch(0, stub->name(), "", 0, false, 0));
    ConnectionsTree tree(m_doc);
    tree.resize(1400, 800);
    tree.show();
    QVERIFY(QTest::qWaitForWindowExposed(&tree));
    UniverseOutputView *map = tree.m_output;
    map->setUniverse(0);
    map->fitWidth(UniverseOutputView::widthFor(16));
    map->resize(map->sizeHint());
    TestChannels *t = m_doc->testChannels();
    QVERIFY(tree.testButton() != nullptr);
    QCOMPARE(tree.testButton()->text(), QString("Test"));
    QVERIFY(!tree.testBanner()->isVisible());

    // Off: a click does nothing.
    QTest::mouseClick(map, Qt::LeftButton, Qt::NoModifier, map->cellRect(20).center());
    QCOMPARE(t->heldCount(), 0);

    tree.testButton()->click();
    QVERIFY(t->isOn());
    QVERIFY(tree.testBanner()->isVisible());
    QVERIFY2(tree.testBanner()->text().startsWith("TEST MODE:"), qPrintable(tree.testBanner()->text()));
    QVERIFY(!tree.testBanner()->text().contains("0 "));
    // A click at the top of a block: 255; dragged to its bottom: 0.
    const QRect cell = map->cellRect(20);
    QTest::mouseClick(map, Qt::LeftButton, Qt::NoModifier, QPoint(cell.center().x(), cell.top()));
    QCOMPARE(t->heldCount(), 0);              // a click waits out a possible double-click
    QTRY_COMPARE(int(t->value(0, 20)), 255);
    QCOMPARE(tree.testBanner()->text(),
             QString("TEST MODE: 1 channel held over the show. Click Test to let them go."));
    QTest::mousePress(map, Qt::LeftButton, Qt::NoModifier, QPoint(cell.center().x(), cell.top()));
    QMouseEvent move(QEvent::MouseMove, QPointF(cell.center().x(), cell.bottom()),
                     map->mapToGlobal(QPointF(cell.center().x(), cell.bottom())),
                     Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(map, &move);
    QTest::mouseRelease(map, Qt::LeftButton, Qt::NoModifier, QPoint(cell.center().x(), cell.bottom()));
    QCOMPARE(int(t->value(0, 20)), 0);
    QVERIFY(t->holds(0, 20));
    // Right-click lets that channel go.
    QTest::mouseClick(map, Qt::RightButton, Qt::NoModifier, cell.center());
    QCOMPARE(t->heldCount(), 0);

    // A double-click types a value and never sends the first click's value.
    QTimer::singleShot(0, [&]() {
        QInputDialog *d = qobject_cast<QInputDialog *>(modalOrFixtureEditor());
        if (d != nullptr)
        {
            QCOMPARE(t->heldCount(), 0);      // nothing was sent before the dialog opened
            d->setIntValue(77);
            d->accept();
        }
    });
    QTest::mousePress(map, Qt::LeftButton, Qt::NoModifier, map->cellRect(40).center());
    QTest::mouseRelease(map, Qt::LeftButton, Qt::NoModifier, map->cellRect(40).center());
    QMouseEvent dbl(QEvent::MouseButtonDblClick, QPointF(map->cellRect(40).center()),
                    map->mapToGlobal(QPointF(map->cellRect(40).center())),
                    Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(map, &dbl);
    QCOMPARE(int(t->value(0, 40)), 77);
    QTest::qWait(QApplication::doubleClickInterval() + 100);
    QCOMPARE(int(t->value(0, 40)), 77);       // the pending click did not land after it
    t->release(0, 40);

    // Leaving the tab lets go of everything.
    QTest::mouseClick(map, Qt::LeftButton, Qt::NoModifier, map->cellRect(30).center());
    QTRY_COMPARE(t->heldCount(), 1);
    tree.hide();
    QVERIFY(!t->isOn());
    QVERIFY(!tree.testButton()->isChecked());
    tree.show();
    QVERIFY(QTest::qWaitForWindowExposed(&tree));
    QVERIFY(!tree.testBanner()->isVisible());

    // The patch moving under it ends it, and the banner says so.
    tree.testButton()->click();
    QVERIFY(t->isOn());
    Fixture *late = new Fixture(m_doc);
    late->setName("Late");
    late->setChannels(1);
    late->setAddress(200);
    QVERIFY(m_doc->addFixture(late));
    QVERIFY(!t->isOn());
    QVERIFY(!tree.testButton()->isChecked());
    QVERIFY(tree.testBanner()->isVisible());
    QVERIFY2(tree.testBanner()->text().contains("patch"), qPrintable(tree.testBanner()->text()));

    // Operate refuses it, and says why.
    m_doc->setMode(Doc::Operate);
    tree.testButton()->click();
    QVERIFY(!t->isOn());
    QVERIFY(tree.testBanner()->isVisible());
    QVERIFY2(tree.testBanner()->text().contains("Operate"), qPrintable(tree.testBanner()->text()));
    QVERIFY(!tree.testButton()->isChecked());
    m_doc->setMode(Doc::Design);
}

/* Hover: the fixture, its mode and the channel, as the Simple Desk says it. */
void ConnectionsTree_Test::theMapHoverNamesFixtureModeAndChannel()
{
    QVERIFY(kindsFixture(m_doc, 10) != nullptr);
    UniverseOutputView view(m_doc);
    view.setUniverse(0);
    view.fitWidth(UniverseOutputView::widthFor(16));
    view.resize(view.sizeHint());
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    const QString d = view.describe(12);                  // Pan
    QVERIFY2(d.contains("Kinds 1") && d.contains("mode Basic") && d.contains("Pan"), qPrintable(d));
    const QPoint at = view.cellRect(12).center();
    QHelpEvent help(QEvent::ToolTip, at, view.mapToGlobal(at));
    QApplication::sendEvent(&view, &help);
    QTRY_VERIFY(QToolTip::text().isEmpty() == false);
    QVERIFY2(QToolTip::text().contains("Kinds 1") && QToolTip::text().contains("mode Basic")
             && QToolTip::text().contains("Pan"), qPrintable(QToolTip::text()));
    QToolTip::hideText();
}

/* "why does U07 read FART2(SR)": a target's name is kept by its address,
   and outlived the box it was given to. Forgetting a target forgets its
   name unless something still goes by that address; declaring an address
   again opens on the name it has, and an empty answer clears it. */
void ConnectionsTree_Test::aTargetsNameDoesNotOutliveIt()
{
    IOPluginStub *stub = stubOf(m_doc);
    stub->m_supportsTargets = true;
    InputOutputMap *iom = m_doc->inputOutputMap();
    ConnectionsTree tree(m_doc);

    // Forgotten, nothing sending there: its name goes too.
    iom->addManualTarget(stub->name(), 0, "172.18.2.61");
    iom->setTargetAlias("172.18.2.61", "FART2(SR) DMX");
    answerNextMessageBox(QMessageBox::Yes);
    tree.forgetTarget("172.18.2.61");
    QVERIFY(iom->isManualTarget("172.18.2.61") == false);
    QCOMPARE(iom->targetAlias("172.18.2.61"), QString());

    // Forgotten while a universe still sends there: the name stays with it.
    iom->addManualTarget(stub->name(), 0, "172.18.2.62");
    iom->setTargetAlias("172.18.2.62", "WDMX/UST");
    QVERIFY(iom->setOutputPatch(0, stub->name(), "", 0, false, 0));
    QVERIFY(tree.applyTarget(0, stub->name(), 0, "172.18.2.62", 0));
    answerNextMessageBox(QMessageBox::Yes);
    tree.forgetTarget("172.18.2.62");
    QCOMPARE(iom->targetAlias("172.18.2.62"), QString("WDMX/UST"));

    // An address declared again opens on the name it has (a box before it),
    // and what is typed is the name: here, nothing.
    iom->setTargetAlias("172.18.2.61", "FART2(SR) DMX");    // as an older show has it
    QStringList openedOn;
    QStringList answers = QStringList() << "172.18.2.61" << "";
    QTimer driver;
    driver.setInterval(5);
    QObject::connect(&driver, &QTimer::timeout, [&]() {
        QInputDialog *d = qobject_cast<QInputDialog *>(modalOrFixtureEditor());
        if (d == nullptr || answers.isEmpty())
            return;
        openedOn << d->textValue();
        d->setTextValue(answers.takeFirst());
        d->accept();
    });
    driver.start();
    QCOMPARE(tree.addManualTarget(stub->name(), 0), QString("172.18.2.61"));
    driver.stop();
    QCOMPARE(openedOn.count(), 2);
    QCOMPARE(openedOn.at(1), QString("FART2(SR) DMX"));
    QCOMPARE(iom->targetAlias("172.18.2.61"), QString());
}

void ConnectionsTree_Test::aUniverseOpensItsOwnPatchList()
{
    IOPluginStub *stub = fourPortNode(m_doc);
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setOutputPatch(1, stub->name(), "", 0, false, 0));
    const struct { const char *name; quint32 uni; } fx[] = { { "On One", 0 }, { "On Two A", 1 }, { "On Two B", 1 } };
    for (int i = 0; i < 3; i++)
    {
        Fixture *f = new Fixture(m_doc);
        f->setName(fx[i].name);
        f->setUniverse(fx[i].uni);
        f->setAddress(quint32(i) * 10);
        f->setChannels(3);
        QVERIFY(m_doc->addFixture(f));
    }
    ConnectionsTree tree(m_doc);
    showUniverseList(tree);

    const QStringList menu = contextMenuOn(tree, 1, "Patch List for U2");
    QVERIFY2(menu.contains("Patch List for U2…"), qPrintable(menu.join(" | ")));
    QApplication::processEvents();
    PatchListDialog *dlg = tree.findChild<PatchListDialog *>();
    QVERIFY(dlg != nullptr);
    QVERIFY(dlg->isVisible());
    QStringList names;
    foreach (const PatchList::Row &r, dlg->shownRows())
        names << r.name;
    names.sort();
    QCOMPARE(names, QStringList({ "On Two A", "On Two B" }));
    QCOMPARE(dlg->windowTitle(), QString("Patch List for U2"));
    delete dlg;
}

void ConnectionsTree_Test::aUniversesMenuHasNoEditConnection()
{
    IOPluginStub *stub = fourPortNode(m_doc);
    stub->m_nameOverride = "ArtNet";
    stub->m_canConfigure = true;
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setOutputPatch(1, stub->name(), "", 0, false, 0));
    ConnectionsTree tree(m_doc);
    showUniverseList(tree);

    /* Where a universe goes is set in the settings beside the list; the
       window that repeated them is not on the menu. */
    const QStringList patched = contextMenuOn(tree, 1, QString());
    QVERIFY2(patched.contains("Edit Connection…") == false, qPrintable(patched.join(" | ")));
    // The editing entries the window replaced stay gone.
    const QStringList gone = QStringList() << "Change Interface / Target…" << "Configure interface…"
        << "Transmit mode" << "Passthrough" << "Feedback to" << "Input profile"
        << "MIDI output mode" << "Change feedback address / port…";
    foreach (const QString &g, gone)
        QVERIFY2(patched.contains(g) == false, qPrintable(g + " still in: " + patched.join(" | ")));
    // What is not editing stays.
    QVERIFY(patched.contains("Rename Universe…"));
    QVERIFY(patched.contains("Unpatch from This Interface"));
    QVERIFY(patched.contains("Delete Universe…"));
    // The right-click canon: the list's own items on top, the row's Delete last.
    QStringList named = patched;
    named.removeAll(QString());
    QCOMPARE(named.first(), QString("Add Universe"));
    QCOMPARE(named.last(), QString("Delete Universe…"));

    // An unpatched universe: neither.
    const QStringList unpatched = contextMenuOn(tree, 4, QString());
    QVERIFY2(unpatched.contains("Edit Connection…") == false, qPrintable(unpatched.join(" | ")));
    QVERIFY(unpatched.contains("Patch to…") == false);
    QVERIFY(unpatched.contains("Rename Universe…"));
}

/* Review of c54477406 (independent), V5: the Connection editor moving an
   aimed Art-Net leg to another interface, same node and port. apply() calls
   setOutputPatch(..., line) with no parameters -- the leg opens on the
   plugin's default target, broadcast on the universe's own Port-Address --
   lets the frame lock go, emits outputPatchChanged, and only then sets the
   target (setPluginParameters()). A frame the universe thread sends in that
   gap (simulated here from the signal, which is emitted inside it) goes to
   broadcast. Review 21 says "never a frame to the default target". */
void ConnectionsTree_Test::r21r_editorLineChangeSendsNothingToTheDefault()
{
    IOPluginStub *stub = fourPortNode(m_doc);
    stub->m_nameOverride = "ArtNet";
    InputOutputMap *iom = m_doc->inputOutputMap();
    QMap<QString, QVariant> node;
    node.insert("outputIP", "10.1.1.9");
    node.insert("outputUni", 0x123);
    QVERIFY(iom->setOutputPatch(3, "ArtNet", "", 0, false, 0, node));
    Universe *u = iom->universe(3);
    u->write(0, 90, true);
    QStringList between;
    int frames = 0;
    QMetaObject::Connection tick = connect(u, &Universe::outputPatchChanged, this, [&]() {
        stub->m_lastByTarget.clear();
        u->dumpOutput(u->postGMValues()->mid(0, u->usedChannels()), true);
        between << stub->m_lastByTarget.keys();
        frames++;
    });
    ConnectionEditor ed(m_doc, 3);
    QCOMPARE(ed.m_interfaceCombo->currentIndex(), 0);
    ed.m_interfaceCombo->setCurrentIndex(2);
    ed.m_targetCombo->setCurrentIndex(0);
    ed.m_targetIP->setText("10.1.1.9");
    ed.slotTargetTyped();
    ed.m_targetPort->setText("1:2:3");
    const bool applied = ed.apply();
    disconnect(tick);
    QVERIFY2(applied, qPrintable(ed.error()));
    QCOMPARE(u->outputPatch(0)->output(), quint32(2));
    QCOMPARE(u->outputPatch(0)->getPluginParameters().value("outputIP").toString(), QString("10.1.1.9"));
    QVERIFY2(frames > 0, "no frame was simulated in the gap");
    /* Since 0.4.12 the line is opened and aimed after the universe claim
       (IODeferral) and the patch sends nothing until it has been: a frame
       in the gap goes nowhere -- never to broadcast. */
    QVERIFY2(between.isEmpty(),
             qPrintable("the Connection editor's line change sent a frame in the gap: " + between.join(", ")));
}

/* Review of c54477406 (independent), V5b: as V5, a universe with a
   Show-only fixture, to another node on the new interface. No thread
   needed: the move opens the new line on its default target, then
   setPluginParameters() sees a retarget (the patch's cached node differs)
   and sends the closing frame to where the line is now -- broadcast on the
   universe's own Port-Address. UniversePatcher::retargetPatch() with a new
   interface does the same (setOutputPatch(), then applyTarget()). */
void ConnectionsTree_Test::r21r_editorLineChangeSendsNoClosingFrameToTheDefault()
{
    IOPluginStub *stub = fourPortNode(m_doc);
    stub->m_nameOverride = "ArtNet";
    InputOutputMap *iom = m_doc->inputOutputMap();
    QMap<QString, QVariant> node;
    node.insert("outputIP", "10.1.1.9");
    node.insert("outputUni", 0x123);
    QVERIFY(iom->setOutputPatch(3, "ArtNet", "", 0, false, 0, node));
    Universe *u = iom->universe(3);
    u->markShowOnly(14, true, 0);
    u->write(0, 90, true);
    u->dumpOutput(u->postGMValues()->mid(0, u->usedChannels()), true);
    ConnectionEditor ed(m_doc, 3);
    ed.m_interfaceCombo->setCurrentIndex(2);
    ed.m_targetCombo->setCurrentIndex(0);
    ed.m_targetIP->setText("10.1.1.10");
    ed.slotTargetTyped();
    ed.m_targetPort->setText("1:2:3");
    stub->m_lastByTarget.clear();
    const bool applied = ed.apply();
    const QStringList got = stub->m_lastByTarget.keys();
    stub->m_lastByTarget.clear();
    QVERIFY2(applied, qPrintable(ed.error()));
    QCOMPARE(u->outputPatch(0)->output(), quint32(2));
    QCOMPARE(u->outputPatch(0)->getPluginParameters().value("outputIP").toString(), QString("10.1.1.10"));
    QVERIFY2(got.contains("default/2") == false,
             qPrintable("moving an aimed leg to another interface sent its closing frame to broadcast: "
                        + got.join(", ")));
}

/* Answers the "Send from ...?" box the editor asks before it patches a kept
   leg again (yes or Cancel), counting the asks and keeping their words. */
struct RebindBox
{
    int asked = 0;
    QString text;
    QTimer timer;
    explicit RebindBox(bool yes)
    {
        timer.setInterval(5);
        QObject::connect(&timer, &QTimer::timeout, [this, yes]() {
            foreach (QWidget *w, QApplication::topLevelWidgets())
            {
                QMessageBox *box = qobject_cast<QMessageBox *>(w);
                if (box == nullptr || box->objectName() != QLatin1String("rebindConfirm")
                        || box->isVisible() == false)
                    continue;
                ++asked;
                text = box->text() + QLatin1Char('\n') + box->informativeText();
                const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
                if (dir.isEmpty() == false)
                {
                    QDir().mkpath(dir);
                    box->grab().save(QString("%1/%2-rebind-confirm.png").arg(dir,
                        qEnvironmentVariable("QLC_SHOT_PREFIX", QStringLiteral("after"))));
                }
                foreach (QAbstractButton *b, box->buttons())
                    if (box->buttonRole(b) == (yes ? QMessageBox::AcceptRole : QMessageBox::RejectRole))
                    {
                        b->click();
                        return;
                    }
            }
        });
        timer.start();
    }
};

/* The output patches of the saved show, each element as written. */
static QString savedOutputPatches(InputOutputMap *iom)
{
    QByteArray xml;
    QBuffer buf(&xml);
    buf.open(QIODevice::WriteOnly);
    QXmlStreamWriter w(&buf);
    w.writeStartDocument();
    iom->saveXML(&w);
    w.writeEndDocument();
    static const QRegularExpression rx(QStringLiteral("<Output\\b[^>]*?(/>|>.*?</Output>)"),
                                       QRegularExpression::DotMatchesEverythingOption);
    QStringList out;
    QRegularExpressionMatchIterator it = rx.globalMatch(QString::fromUtf8(xml));
    while (it.hasNext())
        out << it.next().captured(0);
    return out.join(QLatin1Char('\n'));
}

/* This computer: en0 on 10.254.1.1/24 only, routing nothing else. */
static void officeMac()
{
    NetworkRoute::LocalAddress home;
    home.iface = "en0"; home.ip = QHostAddress("10.254.1.1"); home.prefix = 24;
    NetworkRoute::setResolverForTest(
        [home]() { return QList<NetworkRoute::LocalAddress>() << home; },
        [](const QHostAddress &to) {
            return to.isInSubnet(QHostAddress("10.254.1.0"), 24) ? QHostAddress("10.254.1.1")
                                                                 : QHostAddress();
        });
}

/* A show from the other Mac: universe 1 unicast to 192.0.2.77 0:0:1 and
   universe 2 broadcast, both on its show-VLAN interface (10.254.9.126),
   which this computer does not have. */
static IOPluginStub *keptLegsShow(Doc *doc)
{
    IOPluginStub *stub = fourPortNode(doc);
    stub->m_nameOverride = "ArtNet";
    stub->m_lineNames = QStringList() << "10.254.1.1";
    officeMac();
    InputOutputMap *iom = doc->inputOutputMap();
    Universe::OfflinePatch uni;
    uni.tag = Universe::OutputPatchTag;
    uni.plugin = stub->name();
    uni.uid = "10.254.9.126";
    uni.line = 1;
    uni.params["outputIP"] = "192.0.2.77";
    uni.params["outputUni"] = "1";
    iom->loadPatch(0, uni);
    Universe::OfflinePatch bc;
    bc.tag = Universe::OutputPatchTag;
    bc.plugin = stub->name();
    bc.uid = "10.254.9.126";
    bc.line = 1;
    bc.network = "10.254.9.0/24";
    iom->loadPatch(1, bc);
    return stub;
}

/* An Art-Net destination on a network this computer is not on (192.0.2.x:
   documentation range, never routable) is accepted and saved, and sends
   nothing; the field says "Not connected" beside it, never refuses. On a
   connected network it says nothing, and "Not available" only when the
   plugin reports it not answering. */
void ConnectionsTree_Test::offNetworkArtNetIpIsKeptAndSaysNotConnected()
{
    IOPluginStub *stub = fourPortNode(m_doc);
    stub->m_nameOverride = "ArtNet";
    stub->m_lineNames = QStringList() << "10.254.1.1" << "10.254.2.1";
    InputOutputMap *iom = m_doc->inputOutputMap();
    // Both interfaces are this computer's (reachStatus() asks the machine).
    NetworkRoute::LocalAddress a, b;
    a.iface = "en0"; a.ip = QHostAddress("10.254.1.1"); a.prefix = 24;
    b.iface = "en1"; b.ip = QHostAddress("10.254.2.1"); b.prefix = 24;
    NetworkRoute::setResolverForTest(
        [a, b]() { return QList<NetworkRoute::LocalAddress>() << a << b; },
        [](const QHostAddress &to) {
            return to.isInSubnet(QHostAddress("10.254.1.0"), 24) ? QHostAddress("10.254.1.1")
                 : to.isInSubnet(QHostAddress("10.254.2.0"), 24) ? QHostAddress("10.254.2.1")
                 : QHostAddress();
        });
    auto reset = qScopeGuard([]() { NetworkRoute::setResolverForTest(nullptr, nullptr); });

    ConnectionEditor ed(m_doc, 3);
    pickProtocol(ed, "ArtNet");
    ed.m_targetCombo->setCurrentIndex(0);
    ed.m_targetIP->setText("192.0.2.77");
    ed.slotTargetTyped();
    QCOMPARE(ed.m_targetReach->text(), QString("Not connected"));
    QVERIFY2(ed.apply(), qPrintable(ed.error()));
    // Kept as typed, nothing opened (finding 1 of the c3e4ac31d review).
    QCOMPARE(iom->universe(3)->outputPatchesCount(), 0);
    QVERIFY(stub->m_openOutputs.isEmpty());
    QCOMPARE(iom->universe(3)->offlinePatches().count(), 1);
    QCOMPARE(iom->universe(3)->offlinePatches().first().params.value("outputIP").toString(),
             QString("192.0.2.77"));

    // Reopened on the saved patch: still kept, still said.
    ConnectionEditor again(m_doc, 3);
    QCOMPARE(again.m_targetIP->text(), QString("192.0.2.77"));
    QCOMPARE(again.m_targetReach->text(), QString("Not connected"));

    // On a network the computer is on: nothing said; it sends from there
    // once the interface it will use is confirmed.
    again.m_targetIP->setText("10.254.2.77");
    again.slotTargetTyped();
    QVERIFY2(again.m_targetReach->text().isEmpty(), qPrintable(again.m_targetReach->text()));
    {
        RebindBox yes(true);
        QVERIFY2(again.apply(), qPrintable(again.error()));
        QCOMPARE(yes.asked, 1);
    }
    OutputPatch *op = iom->universe(3)->outputPatch(0);
    QVERIFY(op != nullptr && op->isPending() == false);
    QCOMPARE(op->getPluginParameters().value("outputIP").toString(), QString("10.254.2.77"));
    QVERIFY(iom->universe(3)->offlinePatches().isEmpty());

    // Broadcast: nothing said either.
    again.m_targetIP->clear();
    again.slotTargetTyped();
    QVERIFY(again.m_targetReach->text().isEmpty());

    // Connected, but the plugin says nothing answers from there.
    stub->m_outputProblems[3] = QStringList() << "Art-Net node 10.254.2.77: stopped answering";
    ConnectionEditor quiet(m_doc, 3);
    quiet.m_targetIP->setText("10.254.2.77");
    quiet.slotTargetTyped();
    QCOMPARE(quiet.m_targetReach->text(), QString("Not available"));

    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty() == false)
    {
        QDir().mkpath(dir);
        ed.m_targetIP->setText("192.0.2.77");
        ed.slotTargetTyped();
        ed.resize(900, 700);
        ed.show();
        QApplication::processEvents();
        ed.grab().save(QString("%1/%2-artnet-offnet-ip.png").arg(dir,
            qEnvironmentVariable("QLC_SHOT_PREFIX", QStringLiteral("after"))));
    }
}

/* Under an output: where it goes, never this computer's own interface IP. */
void ConnectionsTree_Test::outputCellNamesTheDestinationNotTheLocalIp()
{
    IOPluginStub *stub = fourPortNode(m_doc);
    stub->m_nameOverride = "ArtNet";
    stub->m_lineNames = QStringList() << "10.254.1.1" << "10.254.2.1";
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setOutputPatch(0, stub->name(), "", 1, false, 0));
    OutputPatch *op = iom->universe(0)->outputPatch(0);
    op->setPluginParameter("outputIP", "192.0.2.77");
    op->setPluginParameter("outputUni", 5);
    QVERIFY(iom->setOutputPatch(1, stub->name(), "", 0, false, 0));

    ConnectionsTree tree(m_doc);
    showUniverseList(tree);
    tree.m_refreshTimer->stop();
    QTreeWidgetItem *one = universeRow(tree.m_tree, 0);
    QVERIFY(one != nullptr);
    QCOMPARE(one->text(COL_OUTPUT), QString("192.0.2.77"));
    QCOMPARE(one->text(COL_PROTO), QString("A"));
    QCOMPARE(one->text(COL_U), QString("5"));
    QVERIFY(one->text(COL_OUTPUT).contains("10.254.2.1") == false);
    QTreeWidgetItem *two = universeRow(tree.m_tree, 1);
    QVERIFY(two != nullptr);
    QVERIFY2(two->text(COL_OUTPUT).startsWith("broadcast"), qPrintable(two->text(COL_OUTPUT)));
    QCOMPARE(two->text(COL_U), QString("1"));
    QVERIFY(two->text(COL_OUTPUT).contains("10.254.1.1") == false);

    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty() == false)
    {
        QDir().mkpath(dir);
        tree.resize(1100, 500);
        tree.show();
        QApplication::processEvents();
        tree.grab().save(QString("%1/%2-output-destination.png").arg(dir,
            qEnvironmentVariable("QLC_SHOT_PREFIX", QStringLiteral("after"))));
    }
}

/* The device tree (By universe unticked): a universe's row and its tooltip say
   where it goes, never this computer's own interface address. */
void ConnectionsTree_Test::deviceTreeNamesTheDestinationNotTheLocalIp()
{
    IOPluginStub *stub = fourPortNode(m_doc);
    stub->m_nameOverride = "ArtNet";
    stub->m_lineNames = QStringList() << "10.254.1.1" << "10.254.2.1";
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setOutputPatch(0, stub->name(), "", 1, false, 0));
    OutputPatch *op = iom->universe(0)->outputPatch(0);
    op->setPluginParameter("outputIP", "192.0.2.77");
    op->setPluginParameter("outputUni", 5);
    QVERIFY(iom->setOutputPatch(1, stub->name(), "", 1, false, 0));

    ConnectionsTree tree(m_doc);
    tree.resize(1100, 600);
    tree.m_byUniverse->setChecked(false);
    tree.show();
    tree.refresh();
    QApplication::processEvents();
    tree.m_refreshTimer->stop();
    tree.m_tree->expandAll();

    auto deviceRow = [&](quint32 id) -> QTreeWidgetItem * {
        foreach (QTreeWidgetItem *it, allItems(tree.m_tree))
            if (it->data(COL_NAME, ROLE_KIND).toInt() == KIND_UNIVERSE
                    && it->data(COL_NAME, ROLE_UNIVERSE).isValid()
                    && it->data(COL_NAME, ROLE_UNIVERSE).toUInt() == id
                    && it->toolTip(COL_NAME).isEmpty() == false)
                return it;
        return nullptr;
    };
    QTreeWidgetItem *bcast = deviceRow(1);
    QStringList dump;
    foreach (QTreeWidgetItem *it, allItems(tree.m_tree))
        dump << it->text(COL_NAME) + " | " + it->text(COL_DETAIL) + " | " + it->toolTip(COL_NAME).left(60);
    QVERIFY2(bcast != nullptr, qPrintable(dump.join("\n")));
    QVERIFY2(bcast->toolTip(COL_NAME).contains("broadcast"), qPrintable(bcast->toolTip(COL_NAME)));
    QVERIFY2(bcast->toolTip(COL_NAME).contains("10.254.2.1") == false, qPrintable(bcast->toolTip(COL_NAME)));
    QVERIFY(bcast->text(COL_DETAIL).contains("broadcast"));

    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty() == false)
    {
        QDir().mkpath(dir);
        tree.grab().save(QString("%1/%2-device-tree.png").arg(dir,
            qEnvironmentVariable("QLC_SHOT_PREFIX", QStringLiteral("after"))));
    }
}

/* The same, from the By universe table's own IP cell: an address on no
   network this computer is on is committed as typed -- no refusal, no quiet
   fall-back to broadcast -- and kept: the live leg stops, nothing is sent
   out of the default route. Its U cell then edits the kept leg. */
void ConnectionsTree_Test::offNetworkIpCommitsFromTheTreeCell()
{
    IOPluginStub *stub = fourPortNode(m_doc);
    stub->m_nameOverride = "ArtNet";
    stub->m_lineNames = QStringList() << "10.254.1.1" << "10.254.2.1";
    NetworkRoute::LocalAddress a, b;
    a.iface = "en0"; a.ip = QHostAddress("10.254.1.1"); a.prefix = 24;
    b.iface = "en1"; b.ip = QHostAddress("10.254.2.1"); b.prefix = 24;
    NetworkRoute::setResolverForTest(
        [a, b]() { return QList<NetworkRoute::LocalAddress>() << a << b; },
        [](const QHostAddress &to) {
            return to.isInSubnet(QHostAddress("10.254.2.0"), 24) ? QHostAddress("10.254.2.1")
                                                                 : QHostAddress("10.254.1.1");
        });
    auto reset = qScopeGuard([]() { NetworkRoute::setResolverForTest(nullptr, nullptr); });
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setOutputPatch(0, stub->name(), "", 1, false, 0));

    ConnectionsTree tree(m_doc);
    QString error;
    QVERIFY2(tree.commitCell(0, COL_IP, "192.0.2.77", &error), qPrintable(error));
    QCOMPARE(iom->universe(0)->outputPatchesCount(), 0);
    QVERIFY(stub->m_openOutputs.isEmpty());
    QCOMPARE(iom->universe(0)->offlinePatches().count(), 1);
    QCOMPARE(iom->universe(0)->offlinePatches().first().params.value("outputIP").toString(),
             QString("192.0.2.77"));
    QVERIFY2(tree.commitCell(0, COL_U, "7", &error), qPrintable(error));
    QCOMPARE(iom->universe(0)->outputPatchesCount(), 0);
    QCOMPARE(iom->universe(0)->offlinePatches().count(), 1);
    const Universe::OfflinePatch kept = iom->universe(0)->offlinePatches().first();
    QCOMPARE(kept.params.value("outputIP").toString(), QString("192.0.2.77"));
    QCOMPARE(kept.params.value("outputUni").toUInt(), quint32(7));
}

/* A show patched on another Mac's interface (a show VLAN address this computer
   has no network on): the Output cell names where it goes, never that
   interface's IP; the editor still shows the saved patch (Art-Net, the
   saved interface said to be absent, Send To and the universe filled in) and
   opening it changes nothing; Art-Net can be picked and applied; saving the
   show keeps the patch as it was. */
void ConnectionsTree_Test::aPatchOnAnAbsentInterfaceStillReadsAndEdits()
{
    IOPluginStub *stub = fourPortNode(m_doc);
    stub->m_nameOverride = "ArtNet";
    stub->m_lineNames = QStringList() << "10.254.1.1";
    InputOutputMap *iom = m_doc->inputOutputMap();
    NetworkRoute::LocalAddress home;
    home.iface = "en0"; home.ip = QHostAddress("10.254.1.1"); home.prefix = 24;
    NetworkRoute::setResolverForTest(
        [home]() { return QList<NetworkRoute::LocalAddress>() << home; },
        [](const QHostAddress &) { return QHostAddress("10.254.1.1"); });

    Universe::OfflinePatch uni;                 // unicast
    uni.tag = Universe::OutputPatchTag;
    uni.plugin = stub->name();
    uni.uid = "10.254.9.126";                   // the other Mac's show-VLAN address
    uni.line = 1;
    uni.params["outputIP"] = "192.0.2.77";
    uni.params["outputUni"] = "1";
    iom->loadPatch(0, uni);
    Universe::OfflinePatch bc;                  // broadcast on that interface
    bc.tag = Universe::OutputPatchTag;
    bc.plugin = stub->name();
    bc.uid = "10.254.9.126";
    bc.line = 1;
    bc.network = "10.254.9.0/24";
    iom->loadPatch(1, bc);
    QVERIFY(iom->outputPatch(0, 0) != nullptr && iom->outputPatch(0, 0)->isPending());
    QVERIFY(iom->outputPatch(1, 0) != nullptr && iom->outputPatch(1, 0)->isPending());

    // 1. The Output cell: the destination, the marker saying Not connected.
    {
        ConnectionsTree tree(m_doc);
        showUniverseList(tree);
        tree.m_refreshTimer->stop();
        QTreeWidgetItem *a = universeRow(tree.m_tree, 0);
        QTreeWidgetItem *b = universeRow(tree.m_tree, 1);
        QVERIFY(a != nullptr && b != nullptr);
        QCOMPARE(a->text(COL_OUTPUT), QString::fromUtf8("⚠ 192.0.2.77"));
        QCOMPARE(b->text(COL_OUTPUT), QString::fromUtf8("⚠ broadcast"));
        QCOMPARE(a->text(COL_U), QString("1"));
        QCOMPARE(b->text(COL_U), QString("1"));
        QVERIFY2(b->toolTip(COL_OUTPUT).contains("broadcast 10.254.9.255"), qPrintable(b->toolTip(COL_OUTPUT)));
        QVERIFY(a->text(COL_OUTPUT).contains("10.254.9.126") == false);
        QVERIFY(b->text(COL_OUTPUT).contains("10.254.9.126") == false);
        QVERIFY2(a->toolTip(COL_OUTPUT).contains("Not connected"), qPrintable(a->toolTip(COL_OUTPUT)));

        const QString shotDir = qEnvironmentVariable("QLC_SHOT_DIR");
        if (shotDir.isEmpty() == false)
        {
            QDir().mkpath(shotDir);
            tree.resize(1440, 700);
            clickUniverse(tree, 0);
            QApplication::processEvents();
            tree.grab().save(QString("%1/%2-absent-interface.png").arg(shotDir,
                qEnvironmentVariable("QLC_SHOT_PREFIX", QStringLiteral("after"))));
        }
    }

    // 2. The editor shows what is saved, and opening it changes nothing.
    ConnectionEditor ed(m_doc, 0);
    QCOMPARE(ed.m_protocolCombo->currentData().toString(), QString("ArtNet"));
    QCOMPARE(ed.m_targetIP->text(), QString("192.0.2.77"));
    QCOMPARE(ed.m_targetPort->text(), QString("0:0:1"));
    QVERIFY2(ed.m_interfaceAuto->text().contains("10.254.9.126 (not on this computer)"),
             qPrintable(ed.m_interfaceAuto->text()));
    QVERIFY(ed.m_pendingNote->isHidden());
    QCOMPARE(ed.m_targetReach->text(), QString("Not connected"));

    // 4. Opening and saving the show keep the patch as it was.
    QVERIFY(iom->outputPatch(0, 0)->isPending());
    QCOMPARE(iom->outputPatch(0, 0)->outputName(), QString("10.254.9.126"));
    QCOMPARE(iom->outputPatch(0, 0)->getPluginParameters().value("outputIP").toString(),
             QString("192.0.2.77"));
    {
        QBuffer buf;
        buf.open(QIODevice::WriteOnly);
        QXmlStreamWriter w(&buf);
        QVERIFY(iom->saveXML(&w));
        w.writeEndDocument();
        const QString xml = QString::fromUtf8(buf.data());
        QVERIFY2(xml.contains("10.254.9.126") && xml.contains("192.0.2.77"), qPrintable(xml));
    }

    // 3. OK with nothing of its output touched leaves it as saved.
    {
        RebindBox no(false);
        QVERIFY2(ed.apply(), qPrintable(ed.error()));
        QCOMPARE(no.asked, 0);
        QVERIFY(iom->outputPatch(0, 0)->isPending());
        QCOMPARE(iom->outputPatch(0, 0)->outputName(), QString("10.254.9.126"));
    }
    //    Its output edited, still to a node on no network here: kept as
    //    edited, nothing asked, nothing opened (the default route is not
    //    where it goes).
    {
        RebindBox yes(true);
        ed.m_targetPort->setText("0:0:2");
        QVERIFY2(ed.apply(), qPrintable(ed.error()));
        QCOMPARE(yes.asked, 0);
    }
    QCOMPARE(iom->universe(0)->outputPatchesCount(), 0);
    QVERIFY(stub->m_openOutputs.isEmpty());
    QCOMPARE(iom->universe(0)->offlinePatches().count(), 1);
    {
        const Universe::OfflinePatch kept = iom->universe(0)->offlinePatches().first();
        QCOMPARE(kept.plugin, QString("ArtNet"));
        QCOMPARE(kept.params.value("outputIP").toString(), QString("192.0.2.77"));
        QCOMPARE(kept.params.value("outputUni").toUInt(), quint32(2));
    }

    //    To a node on a network that is here: patched again there, once the
    //    user has seen which interface and said yes.
    ConnectionEditor fresh(m_doc, 1);
    QCOMPARE(fresh.m_protocolCombo->currentData().toString(), QString("ArtNet"));
    QVERIFY(fresh.m_targetIP->text().isEmpty());        // broadcast
    fresh.m_targetIP->setText("10.254.1.50");
    fresh.slotTargetTyped();
    {
        RebindBox yes(true);
        QVERIFY2(fresh.apply(), qPrintable(fresh.error()));
        QCOMPARE(yes.asked, 1);
        QVERIFY2(yes.text.contains("en0 · 10.254.1.1") && yes.text.contains("10.254.1.50"),
                 qPrintable(yes.text));
    }
    OutputPatch *op = iom->outputPatch(1, 0);
    QVERIFY(op != nullptr && op->isPending() == false);
    QCOMPARE(op->plugin()->name(), QString("ArtNet"));
    QCOMPARE(op->getPluginParameters().value("outputIP").toString(), QString("10.254.1.50"));
    NetworkRoute::setResolverForTest(nullptr, nullptr);

    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty() == false)
        QDir().mkpath(dir);
}

/* evoms, build 6208: universe 3 "U3-WDMX" goes out twice on Art-Net -- a
   broadcast from this Mac's wifi, live, and a unicast to 172.18.2.7 0:0:1
   on the show VLAN. The Output cell named the live broadcast by the other
   leg's IP: the plugin keeps one parameter store per universe, and a leg
   opened on a second line took over the first line's target with it
   (QLCIOPlugin::addToMap()), kept after that leg's interface went. */
namespace
{
NetworkRoute::LocalAddress localAddress(const char *iface, const char *ip, int prefix)
{
    NetworkRoute::LocalAddress a;
    a.iface = iface; a.ip = QHostAddress(QString(ip)); a.prefix = prefix;
    return a;
}

/* This Mac: wifi 192.168.20.157/23, the default route; with @p showVlan the
   show VLAN's 172.18.2.126/24 too. */
void evoms(bool showVlan)
{
    QList<NetworkRoute::LocalAddress> here;
    here << localAddress("lo0", "127.0.0.1", 8) << localAddress("en0", "192.168.20.157", 23);
    if (showVlan)
        here << localAddress("en7", "172.18.2.126", 24);
    NetworkRoute::setResolverForTest(
        [here]() { return here; },
        [showVlan](const QHostAddress &to) {
            if (to.isLoopback())
                return QHostAddress("127.0.0.1");
            if (showVlan && to.isInSubnet(QHostAddress("172.18.2.0"), 24))
                return QHostAddress("172.18.2.126");
            return QHostAddress("192.168.20.157");
        });
}

Universe::OfflinePatch wifiBroadcastLeg()
{
    Universe::OfflinePatch p;
    p.tag = Universe::OutputPatchTag;
    p.plugin = "ArtNet";
    p.uid = "192.168.20.157";
    p.line = 1;
    p.network = "192.168.20.0/23";
    p.params["UniverseChannels"] = "393";
    p.params["transmitMode"] = "Standard";
    return p;
}

Universe::OfflinePatch showVlanLeg()
{
    Universe::OfflinePatch p;
    p.tag = Universe::OutputPatchTag;
    p.plugin = "ArtNet";
    p.uid = "172.18.2.126";
    p.line = 1;
    p.network = "172.18.2.0/24";
    p.params["outputIP"] = "172.18.2.7";
    p.params["outputUni"] = "1";
    return p;
}

QString legDump(Universe *u)
{
    QStringList out;
    for (int i = 0; u != nullptr && i < u->outputPatchesCount(); i++)
    {
        OutputPatch *op = u->outputPatch(i);
        QStringList kv;
        const QMap<QString, QVariant> pp = op->getPluginParameters();
        for (auto it = pp.constBegin(); it != pp.constEnd(); ++it)
            kv << it.key() + "=" + it.value().toString();
        out << QString("leg %1 %2 line %3 pending %4 {%5}").arg(i).arg(op->outputName())
                   .arg(op->output()).arg(op->isPending()).arg(kv.join(","));
    }
    return out.join("\n");
}
} // namespace

void ConnectionsTree_Test::eachOutputLegReadsItsOwnDestination()
{
    IOPluginStub *stub = fourPortNode(m_doc);
    stub->m_nameOverride = "ArtNet";
    stub->m_lineNames = QStringList() << "127.0.0.1" << "192.168.20.157" << "172.18.2.126";
    auto reset = qScopeGuard([]() { NetworkRoute::setResolverForTest(nullptr, nullptr); });
    InputOutputMap *iom = m_doc->inputOutputMap();
    const quint32 U3 = 2;
    Universe *u = iom->universe(U3);

    /* Docked: both legs live, the show VLAN's opened first (the order a
       reconnect of the wifi leg leaves them in). */
    evoms(true);
    iom->loadPatch(U3, showVlanLeg());
    iom->loadPatch(U3, wifiBroadcastLeg());
    QCOMPARE(u->outputPatchesCount(), 2);
    QVERIFY2(u->outputPatch(0)->isPending() == false && u->outputPatch(0)->output() == 2, qPrintable(legDump(u)));
    QVERIFY2(u->outputPatch(1)->isPending() == false && u->outputPatch(1)->output() == 1, qPrintable(legDump(u)));
    // Live + live: each its own target.
    QVERIFY2(u->outputPatch(1)->getPluginParameters().contains("outputIP") == false, qPrintable(legDump(u)));
    QCOMPARE(u->outputPatch(0)->getPluginParameters().value("outputIP").toString(), QString("172.18.2.7"));

    ConnectionsTree tree(m_doc);
    showUniverseList(tree);
    tree.m_refreshTimer->stop();
    const QString vlan = QString::fromUtf8("172.18.2.7");
    const QString wifi = QString::fromUtf8("broadcast");
    auto row = [&]() {
        tree.refresh();
        QApplication::processEvents();
        return universeRow(tree.m_tree, U3);
    };
    const QString mark = QString::fromUtf8("⚠ ");
    {
        QTreeWidgetItem *r = row();
        QVERIFY(r != nullptr);
        /* Q452 A: a row per output under the universe's, which reads how
           many; the broadcast beside a unicast is said (⚠, not red). */
        QVERIFY2(r->childCount() == 2, qPrintable(r->text(COL_OUTPUT) + "\n" + legDump(u)));
        QCOMPARE(r->text(COL_OUTPUT), mark + "2 outputs");
        QCOMPARE(r->child(0)->data(COL_NAME, ROLE_KIND).toInt(), KIND_OUTPUT_LEG);
        QCOMPARE(r->child(0)->text(COL_OUTPUT), vlan);
        QCOMPARE(r->child(0)->text(COL_IP), QString("172.18.2.7"));
        QCOMPARE(r->child(0)->text(COL_U), QString("1"));
        QCOMPARE(r->child(1)->text(COL_OUTPUT), mark + wifi);
        QCOMPARE(r->child(1)->text(COL_IP), QString("broadcast"));
        QCOMPARE(r->child(1)->text(COL_U), QString("2"));
        const QString tip = r->child(1)->toolTip(COL_OUTPUT);
        QVERIFY2(tip.contains("broadcast") && tip.contains("A broadcast beside an output to a node"),
                 qPrintable(tip));
        QVERIFY2(tip.contains("Not connected") == false, qPrintable(tip));
    }

    // Undocked: the show VLAN's leg is kept for its interface, the broadcast goes on.
    evoms(false);
    u->outputPatch(0)->setPending(u->outputPatch(0)->plugin(), "172.18.2.126", 2, "172.18.2.0/24");
    iom->retryOfflinePatches();
    QVERIFY2(u->outputPatch(0)->isPending() && u->outputPatch(1)->isPending() == false, qPrintable(legDump(u)));
    QVERIFY2(u->outputPatch(1)->getPluginParameters().contains("outputIP") == false, qPrintable(legDump(u)));
    auto check = [&](const QString &when) {
        QTreeWidgetItem *r = row();
        QVERIFY(r != nullptr);
        QVERIFY2(r->childCount() == 2, qPrintable(when + "\n" + legDump(u)));
        const QString why = when + ": " + r->child(0)->text(COL_OUTPUT) + " | "
                            + r->child(1)->text(COL_OUTPUT) + "\n" + legDump(u);
        // Each output its own destination; only the kept one is "Not connected".
        QVERIFY2(r->child(0)->text(COL_OUTPUT) == mark + vlan, qPrintable(why));
        QVERIFY2(r->child(1)->text(COL_OUTPUT) == mark + wifi, qPrintable(why));
        QCOMPARE(r->child(1)->text(COL_OUTPUT).count("172.18.2.7"), 0);
        QCOMPARE(r->child(0)->text(COL_IP), QString("172.18.2.7"));
        QCOMPARE(r->child(1)->text(COL_IP), QString("broadcast"));
        QVERIFY2(r->child(0)->toolTip(COL_OUTPUT).contains("Not connected: 172.18.2.126 not present"),
                 qPrintable(when + ": " + r->child(0)->toolTip(COL_OUTPUT)));
        QVERIFY2(r->child(1)->toolTip(COL_OUTPUT).contains("Not connected") == false,
                 qPrintable(when + ": " + r->child(1)->toolTip(COL_OUTPUT)));
        QCOMPARE(r->text(COL_OUTPUT), mark + "2 outputs");
        QVERIFY2(r->toolTip(COL_OUTPUT).contains("Output 1: Not connected"), qPrintable(r->toolTip(COL_OUTPUT)));
    };
    check("undocked");
    // The list as it reads now: live broadcast + kept unicast on one universe.
    if (qEnvironmentVariableIsEmpty("QLC_SHOT_DIR") == false)
    {
        const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
        QDir().mkpath(dir);
        tree.m_tree->setCurrentItem(universeRow(tree.m_tree, U3));
        foreach (const QSize &sz, QList<QSize>() << QSize(1024, 640) << QSize(1440, 900) << QSize(1920, 1080))
        {
            tree.resize(sz);
            QApplication::processEvents();
            tree.grab().save(QString("%1/two-outputs-%2x%3.png").arg(dir).arg(sz.width()).arg(sz.height()));
        }
        tree.resize(1000, 600);
        QApplication::processEvents();
    }
    // The universe's row: the pane edits the live leg, Send To empty (broadcast).
    clickUniverse(tree, U3);
    QApplication::processEvents();
    QVERIFY2(tree.m_connPane->m_targetIP->text().isEmpty(),
             qPrintable(tree.m_connPane->m_targetIP->text() + "\n" + legDump(u)));
    QVERIFY(tree.m_connPane->m_pendingNote->isHidden() == false);
    check("after the pane");
    // An output's row: the pane edits that one.
    clickItem(tree, universeRow(tree.m_tree, U3)->child(0));
    QCOMPARE(int(tree.m_connPane->legPick()), int(ConnectionEditor::PickKept));
    QCOMPARE(tree.m_connPane->m_targetIP->text(), QString("172.18.2.7"));
    // The pane says which output it is on.
    QVERIFY2(tree.m_connPane->m_paneTitle->text().endsWith("Output 1 of 2"),
             qPrintable(tree.m_connPane->m_paneTitle->text()));
    clickItem(tree, universeRow(tree.m_tree, U3)->child(1));
    QCOMPARE(int(tree.m_connPane->legPick()), int(ConnectionEditor::PickLive));
    QCOMPARE(tree.m_connPane->legPickIndex(), 1);
    QVERIFY2(tree.m_connPane->m_targetIP->text().isEmpty(), qPrintable(tree.m_connPane->m_targetIP->text()));
    QVERIFY2(tree.m_connPane->m_paneTitle->text().endsWith("Output 2 of 2"),
             qPrintable(tree.m_connPane->m_paneTitle->text()));
    // Dark, an output row picked (not its universe), at the three sizes; Mode whole.
    {
        const QPalette was = QApplication::palette();
        auto back = qScopeGuard([was]() { QApplication::setPalette(was); });
        QPalette macDark = was;
        macDark.setColor(QPalette::Window, QColor("#1e1e1e"));
        macDark.setColor(QPalette::WindowText, QColor("#dfdfdf"));
        macDark.setColor(QPalette::Base, QColor("#171717"));
        macDark.setColor(QPalette::AlternateBase, QColor("#8e8e8e"));
        macDark.setColor(QPalette::Text, QColor("#dfdfdf"));
        QApplication::setPalette(App::themePalette(App::ThemeDefault, macDark));
        const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
        // Mode is opt-in (bench M10): on, spelled out, it must still be whole.
        tree.setUniverseColumnShown(QStringLiteral("mode"), true);
        foreach (const QSize &sz, QList<QSize>() << QSize(1024, 640) << QSize(1440, 900) << QSize(1920, 1080))
        {
            tree.resize(sz);
            QApplication::processEvents();
            tree.fitOutputColumn();
            QApplication::processEvents();
            QTreeWidgetItem *leg = universeRow(tree.m_tree, U3)->child(1);
            QVERIFY(tree.m_tree->isColumnHidden(COL_MODE) == false);
            QVERIFY(leg->isSelected() && universeRow(tree.m_tree, U3)->isSelected() == false);
            const QRect mode = tree.m_tree->visualRect(tree.m_tree->indexFromItem(leg, COL_MODE));
            const int need = QFontMetrics(tree.m_tree->font()).horizontalAdvance(leg->text(COL_MODE));
            QVERIFY2(mode.left() + need <= tree.m_tree->viewport()->width(),
                     qPrintable(QString("Mode cut at %1x%2: %3 + %4 > %5").arg(sz.width()).arg(sz.height())
                                .arg(mode.left()).arg(need).arg(tree.m_tree->viewport()->width())));
            if (dir.isEmpty() == false)
            {
                QDir().mkpath(dir);
                tree.grab().save(QString("%1/two-outputs-dark-%2x%3.png").arg(dir).arg(sz.width()).arg(sz.height()));
            }
        }
        tree.resize(1000, 600);
        QApplication::processEvents();
    }
    QCOMPARE(u->outputPatchesCount(), 2);   // looking changed nothing
    check("after the output rows");

    // Kept + kept: each its own destination, both marked.
    u->outputPatch(1)->setPending(u->outputPatch(1)->plugin(), "192.168.20.157", 1, "192.168.20.0/23");
    {
        QTreeWidgetItem *r = row();
        QCOMPARE(r->child(0)->text(COL_OUTPUT), mark + vlan);
        QCOMPARE(r->child(1)->text(COL_OUTPUT), mark + wifi);
        QCOMPARE(r->child(0)->text(COL_IP), QString("172.18.2.7"));
        QCOMPARE(r->child(1)->text(COL_IP), QString("broadcast"));
    }
}

/* Q452 A: Remove This Output on an output's row takes that one only -- a
   live one closed, a kept one forgotten -- one step of Undo Patch Change;
   the broadcast beside a unicast has its one-click fix on the universe. */
void ConnectionsTree_Test::removeThisOutputTakesOnlyThatOne()
{
    IOPluginStub *stub = fourPortNode(m_doc);
    stub->m_nameOverride = "ArtNet";
    stub->m_lineNames = QStringList() << "127.0.0.1" << "192.168.20.157" << "172.18.2.126";
    auto reset = qScopeGuard([]() { NetworkRoute::setResolverForTest(nullptr, nullptr); });
    InputOutputMap *iom = m_doc->inputOutputMap();
    const quint32 U3 = 2;
    Universe *u = iom->universe(U3);
    evoms(true);
    iom->loadPatch(U3, showVlanLeg());
    iom->loadPatch(U3, wifiBroadcastLeg());
    QCOMPARE(u->outputPatchesCount(), 2);

    ConnectionsTree tree(m_doc);
    showUniverseList(tree);
    tree.m_refreshTimer->stop();
    auto row = [&]() {
        tree.refresh();
        QApplication::processEvents();
        return universeRow(tree.m_tree, U3);
    };
    auto vlanIndex = [&]() {
        for (int i = 0; i < u->outputPatchesCount(); i++)
            if (u->outputPatch(i)->getPluginParameters().value("outputIP").toString() == "172.18.2.7")
                return i;
        return -1;
    };

    // The universe's menu: Add Another Output, the broadcast's fix; no "this interface".
    QStringList seen = contextMenuOnItem(tree, row(), QString(), std::function<void()>(),
                                         "menu-universe-two-outputs");
    QVERIFY2(seen.contains(QString::fromUtf8("Add Another Output…")), qPrintable(seen.join(" | ")));
    QVERIFY2(seen.contains("Remove the Broadcast Output"), qPrintable(seen.join(" | ")));
    QVERIFY2(seen.contains("Unpatch from This Interface") == false, qPrintable(seen.join(" | ")));
    QCOMPARE(u->outputPatchesCount(), 2);   // said, never removed by itself

    // A live one: the broadcast, by its own row.
    seen = contextMenuOnItem(tree, row()->child(1), "Remove This Output", std::function<void()>(),
                             "menu-output-row");
    QVERIFY2(seen.contains("Remove This Output"), qPrintable(seen.join(" | ")));
    QVERIFY2(u->outputPatchesCount() == 1, qPrintable(legDump(u)));
    QVERIFY2(tree.m_note->text().endsWith("is removed: Undo Patch Change puts it back."), qPrintable(tree.m_note->text()));
    QCOMPARE(u->outputPatch(0)->getPluginParameters().value("outputIP").toString(), QString("172.18.2.7"));
    QVERIFY(u->outputPatch(0)->isPending() == false);
    QCOMPARE(row()->childCount(), 0);
    QCOMPARE(row()->text(COL_OUTPUT), QString::fromUtf8("172.18.2.7"));
    QCOMPARE(row()->text(COL_U), QString("1"));
    QVERIFY(m_doc->isModified());

    // One step back.
    QVERIFY(iom->patchUndo()->undo());
    QVERIFY2(u->outputPatchesCount() == 2, qPrintable(legDump(u)));
    QCOMPARE(row()->childCount(), 2);

    // A kept one: the show VLAN's, its interface gone; the broadcast stays live.
    evoms(false);
    const int v = vlanIndex();
    QVERIFY2(v >= 0, qPrintable(legDump(u)));
    u->outputPatch(v)->setPending(u->outputPatch(v)->plugin(), "172.18.2.126", 2, "172.18.2.0/24");
    iom->retryOfflinePatches();
    QTreeWidgetItem *kept = row()->child(v);
    QVERIFY(kept != nullptr);
    QCOMPARE(kept->data(COL_NAME, ROLE_LEGPICK).toInt(), int(ConnectionEditor::PickKept));
    contextMenuOnItem(tree, kept, "Remove This Output");
    QVERIFY2(u->outputPatchesCount() == 1, qPrintable(legDump(u)));
    QVERIFY(u->outputPatch(0)->isPending() == false);
    QVERIFY(u->outputPatch(0)->getPluginParameters().contains("outputIP") == false);
    QCOMPARE(row()->text(COL_OUTPUT), QString::fromUtf8("broadcast"));
    QCOMPARE(row()->text(COL_U), QString("2"));
}

/* Q452 A: Add Another Output… opens the pane on a new output beside the
   others: a protocol picked sends nothing (never a broadcast by itself)
   until Send To says where; then it is the universe's second output. */
void ConnectionsTree_Test::addAnotherOutputWaitsForSendTo()
{
    IOPluginStub *stub = fourPortNode(m_doc);
    stub->m_nameOverride = "ArtNet";
    stub->m_lineNames = QStringList() << "127.0.0.1" << "192.168.20.157" << "172.18.2.126";
    auto reset = qScopeGuard([]() { NetworkRoute::setResolverForTest(nullptr, nullptr); });
    InputOutputMap *iom = m_doc->inputOutputMap();
    const quint32 U3 = 2;
    Universe *u = iom->universe(U3);
    evoms(true);
    iom->loadPatch(U3, showVlanLeg());
    QCOMPARE(u->outputPatchesCount(), 1);

    ConnectionsTree tree(m_doc);
    showUniverseList(tree);
    tree.m_refreshTimer->stop();
    tree.refresh();
    QApplication::processEvents();
    const QStringList seen = contextMenuOn(tree, U3, "Add Another Output");
    QVERIFY2(seen.contains(QString::fromUtf8("Add Another Output…")), qPrintable(seen.join(" | ")));
    ConnectionEditor *pane = tree.m_connPane;
    QCOMPARE(tree.m_paneStack->currentWidget(), static_cast<QWidget *>(pane));
    QCOMPARE(int(pane->legPick()), int(ConnectionEditor::PickNew));
    QCOMPARE(pane->m_protocolCombo->currentData().toString(), QString());

    const int i = pane->m_protocolCombo->findData("ArtNet");
    QVERIFY(i >= 0);
    pane->m_protocolCombo->setCurrentIndex(i);
    QApplication::processEvents();
    pane->commitPending();
    QApplication::processEvents();
    // Nothing sent, nothing added: no broadcast by default.
    QVERIFY2(u->outputPatchesCount() == 1, qPrintable(legDump(u)));
    QCOMPARE(u->outputPatch(0)->getPluginParameters().value("outputIP").toString(), QString("172.18.2.7"));

    QVERIFY2(pane->m_paneTitle->text().endsWith("New output"), qPrintable(pane->m_paneTitle->text()));

    /* A node on the show VLAN: the first output already sends from that
       interface, and a second there would re-aim it -- refused, said. */
    pane->m_targetIP->setText("172.18.2.9");
    pane->updateInterface();   // as typing it does (textEdited): the interface follows
    QVERIFY(pane->commitPending() == false);
    QVERIFY2(pane->m_paneNote->text().contains("already sends from"), qPrintable(pane->m_paneNote->text()));
    QVERIFY2(u->outputPatchesCount() == 1, qPrintable(legDump(u)));
    QCOMPARE(u->outputPatch(0)->getPluginParameters().value("outputIP").toString(), QString("172.18.2.7"));

    // Send To on another network: the second output, the first untouched.
    pane->m_targetIP->setText("192.168.20.60");
    pane->updateInterface();   // as typing it does (textEdited): the interface follows
    QVERIFY2(pane->commitPending(), qPrintable(pane->m_paneNote->text()));
    QApplication::processEvents();
    QVERIFY2(u->outputPatchesCount() == 2, qPrintable(legDump(u)));
    QCOMPARE(u->outputPatch(0)->getPluginParameters().value("outputIP").toString(), QString("172.18.2.7"));
    QCOMPARE(u->outputPatch(1)->getPluginParameters().value("outputIP").toString(), QString("192.168.20.60"));
    tree.refresh();
    QApplication::processEvents();
    QCOMPARE(universeRow(tree.m_tree, U3)->childCount(), 2);
}

/* Review of Q452 A: an output is removed by what it is, never by where it
   sat when its row was drawn. The pane's edit made first (Remove commits
   it) turns output 1 into a kept record and the rest move up; the broadcast
   is still the one removed, never the unicast that moved into its place. */
void ConnectionsTree_Test::removeOutputFindsItAgainAfterACommit()
{
    IOPluginStub *stub = fourPortNode(m_doc);
    stub->m_nameOverride = "ArtNet";
    stub->m_lineNames = QStringList() << "127.0.0.1" << "192.168.20.157" << "172.18.2.126";
    auto reset = qScopeGuard([]() { NetworkRoute::setResolverForTest(nullptr, nullptr); });
    InputOutputMap *iom = m_doc->inputOutputMap();
    const quint32 U3 = 2;
    Universe *u = iom->universe(U3);
    evoms(true);
    iom->loadPatch(U3, showVlanLeg());          // 0: unicast, show VLAN
    iom->loadPatch(U3, wifiBroadcastLeg());     // 1: broadcast, wifi
    Universe::OfflinePatch absent = showVlanLeg(); // 2: unicast, an interface not here
    absent.uid = "10.9.9.1";
    absent.network = "10.9.9.0/24";
    absent.params["outputIP"] = "10.9.9.50";
    iom->loadPatch(U3, absent);
    QVERIFY2(u->outputPatchesCount() == 3 && u->outputPatch(2)->isPending(), qPrintable(legDump(u)));

    ConnectionsTree tree(m_doc);
    showUniverseList(tree);
    tree.m_refreshTimer->stop();
    tree.refresh();
    QApplication::processEvents();
    QTreeWidgetItem *r = universeRow(tree.m_tree, U3);
    QCOMPARE(r->childCount(), 3);
    // The pane on output 1, Send To typed: a node on no network here.
    clickItem(tree, r->child(0));
    QCOMPARE(int(tree.m_connPane->legPick()), int(ConnectionEditor::PickLive));
    tree.m_connPane->m_targetIP->setText("10.77.0.5");
    // Remove the broadcast, by its row: the edit goes first, then the broadcast.
    contextMenuOnItem(tree, universeRow(tree.m_tree, U3)->child(1), "Remove This Output");
    QVERIFY2(u->outputPatchesCount() == 1, qPrintable(legDump(u)));
    QCOMPARE(u->outputPatch(0)->getPluginParameters().value("outputIP").toString(), QString("10.9.9.50"));
    bool kept = false;
    foreach (const Universe::OfflinePatch &p, u->offlinePatches())
        kept = kept || p.params.value("outputIP").toString() == "10.77.0.5";
    QVERIFY2(kept, qPrintable(legDump(u)));
}

/* Review of Q452 A: two outputs kept by where they go (records), one
   reconnected by the kept-patch retry while the row's menu is open: Remove
   This Output on it removes nothing (the note says why), never the other
   record that moved into its place. And the pane on a record stays on it
   when another one before it reconnects. */
void ConnectionsTree_Test::removeOutputRefusesWhenItReconnected()
{
    IOPluginStub *stub = fourPortNode(m_doc);
    stub->m_nameOverride = "ArtNet";
    stub->m_lineNames = QStringList() << "127.0.0.1" << "192.168.20.157" << "172.18.2.126";
    auto reset = qScopeGuard([]() { NetworkRoute::setResolverForTest(nullptr, nullptr); });
    InputOutputMap *iom = m_doc->inputOutputMap();
    const quint32 U3 = 2;
    Universe *u = iom->universe(U3);
    evoms(false);
    auto record = [](const char *ip, const char *network) {
        Universe::OfflinePatch p;
        p.tag = Universe::OutputPatchTag;
        p.plugin = "ArtNet";
        p.line = 1;
        p.network = network;
        p.params["outputIP"] = ip;
        p.params["outputUni"] = "1";
        return p;
    };
    iom->loadPatch(U3, record("172.18.2.7", "172.18.2.0/24"));
    iom->loadPatch(U3, record("10.9.9.50", "10.9.9.0/24"));
    QVERIFY2(u->outputPatchesCount() == 0 && u->offlinePatches().count() == 2,
             qPrintable(legDump(u) + QString(" records %1").arg(u->offlinePatches().count())));

    ConnectionsTree tree(m_doc);
    showUniverseList(tree);
    tree.m_refreshTimer->stop();
    tree.refresh();
    QApplication::processEvents();
    QTreeWidgetItem *r = universeRow(tree.m_tree, U3);
    QCOMPARE(r->childCount(), 2);
    QCOMPARE(r->child(1)->data(COL_NAME, ROLE_LEGPICK).toInt(), int(ConnectionEditor::PickRecord));

    // The pane on the second record; the first reconnects: still the second.
    clickItem(tree, r->child(1));
    QCOMPARE(tree.m_connPane->m_targetIP->text(), QString("10.9.9.50"));
    evoms(true);
    iom->retryOfflinePatches();
    QVERIFY2(u->outputPatchesCount() == 1 && u->offlinePatches().count() == 1, qPrintable(legDump(u)));
    tree.m_connPane->load();
    QCOMPARE(tree.m_connPane->m_targetIP->text(), QString("10.9.9.50"));

    // Back as two records; the first's menu open while it reconnects.
    iom->patchUndo()->clear();
    iom->setOutputPatch(U3, QString(), QString(), 0, false, 0);
    while (u->offlinePatches().count() > 0)
        u->removeOfflinePatch(0);
    evoms(false);
    iom->loadPatch(U3, record("172.18.2.7", "172.18.2.0/24"));
    iom->loadPatch(U3, record("10.9.9.50", "10.9.9.0/24"));
    QCOMPARE(u->offlinePatches().count(), 2);
    tree.m_connPane->setUniverse(0);
    tree.refresh();
    QApplication::processEvents();
    r = universeRow(tree.m_tree, U3);
    QCOMPARE(r->childCount(), 2);
    contextMenuOnItem(tree, r->child(0), "Remove This Output", [iom]() {
        evoms(true);
        iom->retryOfflinePatches();
    });
    QVERIFY2(u->outputPatchesCount() == 1, qPrintable(legDump(u)));
    QCOMPARE(u->offlinePatches().count(), 1);
    QCOMPARE(u->offlinePatches().first().params.value("outputIP").toString(), QString("10.9.9.50"));
    QVERIFY2(tree.noteText().contains("changed while the menu was open"), qPrintable(tree.noteText()));
}

/* The user's rule (053): one universe never broadcasts and unicasts on the
   same network -- the broadcast already reaches that node, which would get
   every frame twice. A broadcast added beside a unicast on its network, or
   a unicast added into a broadcast's network, is refused with a note and
   nothing changes; on different networks both are allowed (with the ⚠
   check-this). A show saved with both is left as it is, its ⚠ saying it is
   not supported, with the one-click fix. */
void ConnectionsTree_Test::broadcastAndUnicastNeverShareANetwork()
{
    IOPluginStub *stub = fourPortNode(m_doc);
    stub->m_nameOverride = "ArtNet";
    stub->m_lineNames = QStringList() << "127.0.0.1" << "192.168.20.157" << "172.18.2.126";
    auto reset = qScopeGuard([]() { NetworkRoute::setResolverForTest(nullptr, nullptr); });
    InputOutputMap *iom = m_doc->inputOutputMap();
    const quint32 U3 = 2;
    Universe *u = iom->universe(U3);
    evoms(true);
    Universe::OfflinePatch wifiUnicast = wifiBroadcastLeg();
    wifiUnicast.params["outputIP"] = "192.168.20.50";
    wifiUnicast.params["outputUni"] = "2";
    iom->loadPatch(U3, wifiUnicast);
    QVERIFY2(u->outputPatchesCount() == 1 && u->outputPatch(0)->output() == 1, qPrintable(legDump(u)));

    ConnectionsTree tree(m_doc);
    showUniverseList(tree);
    tree.m_refreshTimer->stop();
    tree.refresh();
    QApplication::processEvents();
    ConnectionEditor *pane = tree.m_connPane;
    auto addAnother = [&]() {
        pane->setUniverse(U3);      // whatever was typed and refused, gone
        tree.refresh();
        QApplication::processEvents();
        contextMenuOn(tree, U3, "Add Another Output");
        QCOMPARE(int(pane->legPick()), int(ConnectionEditor::PickNew));
        pane->m_protocolCombo->setCurrentIndex(pane->m_protocolCombo->findData("ArtNet"));
        QApplication::processEvents();
    };

    // A broadcast on wifi's network, beside the unicast to a node on it: refused.
    addAnother();
    pane->m_targetIP->setText("192.168.21.255");     // 192.168.20.0/23's broadcast
    pane->updateInterface();
    QVERIFY(pane->commitPending() == false);
    QVERIFY2(pane->m_paneNote->text().contains("already sends to 192.168.20.50"),
             qPrintable(pane->m_paneNote->text()));
    QVERIFY2(u->outputPatchesCount() == 1 && u->offlinePatches().isEmpty(), qPrintable(legDump(u)));
    QCOMPARE(u->outputPatch(0)->getPluginParameters().value("outputIP").toString(), QString("192.168.20.50"));

    // The other way round: a broadcast on wifi, a unicast into its network refused.
    pane->setUniverse(U3);
    iom->setOutputPatch(U3, QString(), QString(), 0, false, 0);
    iom->loadPatch(U3, wifiBroadcastLeg());
    QVERIFY2(u->outputPatchesCount() == 1
             && u->outputPatch(0)->getPluginParameters().contains("outputIP") == false, qPrintable(legDump(u)));
    addAnother();
    pane->m_targetIP->setText("192.168.20.60");
    pane->updateInterface();
    QVERIFY(pane->commitPending() == false);
    QVERIFY2(pane->m_paneNote->text().contains("already broadcasts on 192.168.20.0/23"),
             qPrintable(pane->m_paneNote->text()));
    QVERIFY2(u->outputPatchesCount() == 1 && u->offlinePatches().isEmpty(), qPrintable(legDump(u)));

    // Another network: allowed, said with the check-this ⚠ only.
    addAnother();
    pane->m_targetIP->setText("172.18.2.9");
    pane->updateInterface();
    QVERIFY2(pane->commitPending(), qPrintable(pane->m_paneNote->text()));
    QVERIFY2(u->outputPatchesCount() == 2, qPrintable(legDump(u)));
    tree.refresh();
    QApplication::processEvents();
    QTreeWidgetItem *r = universeRow(tree.m_tree, U3);
    QCOMPARE(r->childCount(), 2);
    QString tip = r->child(0)->toolTip(COL_OUTPUT);
    QVERIFY2(tip.contains("A broadcast beside an output to a node") && tip.contains("Not supported") == false,
             qPrintable(tip));

    // A show saved with both on one network (a kept unicast to 192.168.20.50):
    // left as it is, the ⚠ says not supported, the fix one click away.
    Universe::OfflinePatch saved;
    saved.tag = Universe::OutputPatchTag;
    saved.plugin = "ArtNet";
    saved.network = "192.168.20.0/23";
    saved.params["outputIP"] = "192.168.20.50";
    u->addOfflinePatch(saved);
    tree.refresh();
    QApplication::processEvents();
    r = universeRow(tree.m_tree, U3);
    QCOMPARE(r->childCount(), 3);
    tip = r->child(0)->toolTip(COL_OUTPUT);
    QVERIFY2(tip.contains("Not supported: a broadcast on 192.168.20.0/23 beside an output to 192.168.20.50"),
             qPrintable(tip));
    QVERIFY2(u->outputPatchesCount() == 2 && u->offlinePatches().count() == 1, qPrintable(legDump(u)));
    const QStringList seen = contextMenuOn(tree, U3, QString());
    QVERIFY2(seen.contains("Remove the Broadcast Output"), qPrintable(seen.join(" | ")));
}

/* Q452 A: an output the same as another (protocol, interface, destination,
   universe) is said on its row and the universe's, never removed by itself
   on load; Remove the Duplicate Output takes the second, in one click. */
void ConnectionsTree_Test::duplicateOutputWarnsWithOneClickFix()
{
    IOPluginStub *stub = fourPortNode(m_doc);
    stub->m_nameOverride = "ArtNet";
    stub->m_lineNames = QStringList() << "127.0.0.1" << "192.168.20.157" << "172.18.2.126";
    auto reset = qScopeGuard([]() { NetworkRoute::setResolverForTest(nullptr, nullptr); });
    InputOutputMap *iom = m_doc->inputOutputMap();
    const quint32 U3 = 2;
    Universe *u = iom->universe(U3);
    evoms(false);
    iom->loadPatch(U3, showVlanLeg());
    iom->loadPatch(U3, showVlanLeg());
    QVERIFY2(u->outputPatchesCount() + u->offlinePatches().count() == 2, qPrintable(legDump(u)));

    ConnectionsTree tree(m_doc);
    showUniverseList(tree);
    tree.m_refreshTimer->stop();
    tree.refresh();
    QApplication::processEvents();
    QTreeWidgetItem *r = universeRow(tree.m_tree, U3);
    QVERIFY(r != nullptr);
    QCOMPARE(r->childCount(), 2);
    QVERIFY2(r->child(1)->toolTip(COL_OUTPUT).contains("The same as output 1"),
             qPrintable(r->child(1)->toolTip(COL_OUTPUT)));
    QVERIFY2(r->child(0)->toolTip(COL_OUTPUT).contains("The same as") == false,
             qPrintable(r->child(0)->toolTip(COL_OUTPUT)));
    QVERIFY2(r->toolTip(COL_OUTPUT).contains("Output 2: The same as output 1"),
             qPrintable(r->toolTip(COL_OUTPUT)));

    const QStringList seen = contextMenuOnItem(tree, r, "Remove the Duplicate Output",
                                               std::function<void()>(), "menu-duplicate");
    QVERIFY2(seen.contains("Remove the Duplicate Output"), qPrintable(seen.join(" | ")));
    QVERIFY2(u->outputPatchesCount() + u->offlinePatches().count() == 1, qPrintable(legDump(u)));
    // Bench R4.6: the footer says it, and how to take it back.
    QCOMPARE(tree.m_note->text(), QString("Output 2 of universe 3 is removed: Undo Patch Change puts it back."));
    QVERIFY(tree.m_note->isVisibleTo(&tree));
    tree.refresh();
    QApplication::processEvents();
    r = universeRow(tree.m_tree, U3);
    QCOMPARE(r->childCount(), 0);
    QVERIFY2(r->toolTip(COL_OUTPUT).contains("The same as") == false, qPrintable(r->toolTip(COL_OUTPUT)));
}

/* 060: a universe with the same output twice (a show that came in so) could
   not be edited: each copy's edit clashed with the other. The edit goes
   through and the copy goes in the same undo step, from either copy. */
void ConnectionsTree_Test::editingACopyOfADuplicatedOutputKeepsOne()
{
    IOPluginStub *stub = fourPortNode(m_doc);
    stub->m_nameOverride = "ArtNet";
    stub->m_lineNames = QStringList() << "127.0.0.1" << "192.168.20.157" << "172.18.2.126";
    auto reset = qScopeGuard([]() { NetworkRoute::setResolverForTest(nullptr, nullptr); });
    InputOutputMap *iom = m_doc->inputOutputMap();
    const quint32 U3 = 2;
    Universe *u = iom->universe(U3);
    for (int which = 0; which < 2; which++)
    {
        evoms(true);
        while (u->outputPatchesCount() > 0)
            iom->setOutputPatch(U3, QString(), QString(), 0, false, 0);
        iom->loadPatch(U3, showVlanLeg());
        iom->loadPatch(U3, showVlanLeg());
        QVERIFY2(u->outputPatchesCount() == 2, qPrintable(legDump(u)));

        ConnectionsTree tree(m_doc);
        showUniverseList(tree);
        tree.m_refreshTimer->stop();
        tree.refresh();
        QApplication::processEvents();
        ConnectionEditor *pane = tree.m_connPane;
        pane->setLeg(U3, ConnectionEditor::PickLive, which);
        pane->m_targetIP->setText("172.18.2.99");
        pane->updateInterface();
        QVERIFY2(pane->commitPending(), qPrintable(pane->m_paneNote->text()));
        QApplication::processEvents();
        QVERIFY2(u->outputPatchesCount() == 1, qPrintable(legDump(u)));
        QCOMPARE(u->outputPatch(0)->getPluginParameters().value("outputIP").toString(), QString("172.18.2.99"));
    }
}

/* Review 060a: an exact copy is the whole output -- line and every
   parameter -- never Art-Net's outputIP/outputUni alone. sACN keeps neither,
   so two sACN outputs to different universes on one interface compared
   equal, and editing one removed the other as "a copy". */
void ConnectionsTree_Test::twoSacnOutputsAreNeverACopy()
{
    IOPluginStub *stub = stubOf(m_doc);
    stub->m_nameOverride = "E1.31";
    InputOutputMap *iom = m_doc->inputOutputMap();
    Universe *u = iom->universe(1);
    QVERIFY(iom->setOutputPatch(1, stub->name(), "", 1, false, 0));
    u->outputPatch(0)->setPluginParameter("universe", 5);
    /* Two open outputs of a universe on one line share the plugin's one
       entry; a second one there that differs is one waiting for its line
       (a show that came in so): its own settings, on the same interface. */
    const QString lineName = stub->outputs().value(1);
    QVERIFY(u->setOutputPatchPending(stub, lineName, 1, 1, QString(), false));
    QCOMPARE(u->outputPatchesCount(), 2);
    QVERIFY(u->outputPatch(1)->isPending());
    u->outputPatch(1)->setPluginParameter("universe", 6);
    QVERIFY(ConnectionEditor::isExactCopy(u->outputPatch(0), u->outputPatch(1)) == false);

    // Editing the open one is the one-output-per-interface refusal, not a removal.
    ConnectionEditor ed(m_doc, 1);
    ed.setLeg(1, ConnectionEditor::PickLive, 0);
    ed.m_sacnUniverse->setValue(7);
    QVERIFY(ed.apply() == false);
    QVERIFY2(ed.error().contains("already sends from"), qPrintable(ed.error()));
    QCOMPARE(u->outputPatchesCount(), 2);
    QCOMPARE(u->outputPatch(1)->getPluginParameters().value("universe").toInt(), 6);

    // Every setting the same: a copy ("5" from a show and a typed 5 are one value).
    const QMap<QString, QVariant> open = u->outputPatch(0)->getPluginParameters();
    for (auto it = open.constBegin(); it != open.constEnd(); ++it)
        u->outputPatch(1)->setPluginParameter(it.key(), it.value().toString());
    QVERIFY2(ConnectionEditor::isExactCopy(u->outputPatch(0), u->outputPatch(1)),
             qPrintable(legDump(u)));
}

/* 060: a refused edit in the pane no longer blocks Remove This Output, and
   the refusal's note carries a button to the output it names. */
void ConnectionsTree_Test::removeWinsOverARefusedEditInThePane()
{
    IOPluginStub *stub = fourPortNode(m_doc);
    stub->m_nameOverride = "ArtNet";
    stub->m_lineNames = QStringList() << "127.0.0.1" << "192.168.20.157" << "172.18.2.126";
    auto reset = qScopeGuard([]() { NetworkRoute::setResolverForTest(nullptr, nullptr); });
    InputOutputMap *iom = m_doc->inputOutputMap();
    const quint32 U3 = 2;
    Universe *u = iom->universe(U3);
    evoms(true);
    iom->loadPatch(U3, showVlanLeg());          // 0: unicast, show VLAN
    iom->loadPatch(U3, wifiBroadcastLeg());     // 1: wifi
    QVERIFY2(u->outputPatchesCount() == 2, qPrintable(legDump(u)));

    ConnectionsTree tree(m_doc);
    showUniverseList(tree);
    tree.m_refreshTimer->stop();
    tree.refresh();
    QApplication::processEvents();
    ConnectionEditor *pane = tree.m_connPane;
    tree.m_paneStack->setCurrentWidget(pane);
    pane->setLeg(U3, ConnectionEditor::PickLive, 1);
    pane->m_targetIP->setText("172.18.2.9");
    pane->updateInterface();
    QVERIFY(pane->commitPending() == false);
    QVERIFY2(pane->m_paneNote->text().contains("already sends from"), qPrintable(pane->m_paneNote->text()));
    QVERIFY(pane->m_goOutputButton->isVisibleTo(pane));
    QCOMPARE(pane->m_goOutputButton->text(), QString("Edit output 1"));
    pane->m_goOutputButton->click();
    QCOMPARE(int(pane->legPick()), int(ConnectionEditor::PickLive));
    QVERIFY2(pane->legId() == ConnectionEditor::legIdentity(u, ConnectionEditor::PickLive, 0),
             qPrintable(pane->legId()));

    // Refused again, then the menu's Remove on the other output.
    pane->setLeg(U3, ConnectionEditor::PickLive, 1);
    pane->m_targetIP->setText("172.18.2.9");
    pane->updateInterface();
    QVERIFY(pane->commitPending() == false);
    tree.removeOutputLeg(U3, ConnectionEditor::legIdentity(u, ConnectionEditor::PickLive, 0));
    QVERIFY2(u->outputPatchesCount() == 1, qPrintable(legDump(u)));
}

/* 060: a new node IP with the universe left empty takes the first free port
   address on that node (gaps first), kept records counted. */
void ConnectionsTree_Test::aNewNodeTakesTheFirstFreePortAddress()
{
    IOPluginStub *stub = fourPortNode(m_doc);
    stub->m_nameOverride = "ArtNet";
    InputOutputMap *iom = m_doc->inputOutputMap();
    for (quint32 uni = 0; uni < 3; uni++)
        QVERIFY(iom->setOutputPatch(uni, stub->name(), "", 0, false, 0));
    auto to = [&](quint32 uni, int port) {
        iom->universe(uni)->outputPatch(0)->setPluginParameter("outputIP", "172.18.2.70");
        iom->universe(uni)->outputPatch(0)->setPluginParameter("outputUni", port);
    };
    to(0, 0);
    to(1, 2);
    ConnectionEditor ed(m_doc, 2);
    ed.m_targetIP->setText("172.18.2.70");
    ed.m_targetPort->clear();
    ed.updateInterface();
    ed.slotTargetTyped();
    QVERIFY2(ed.m_targetPort->placeholderText().startsWith("0:0:1 "), qPrintable(ed.m_targetPort->placeholderText()));
    QVERIFY2(ed.apply(), qPrintable(ed.error()));
    QCOMPARE(iom->universe(2)->outputPatch(0)->getPluginParameters().value("outputUni").toUInt(), 1u);
    // A fresh node starts at 0.
    ed.m_targetIP->setText("172.18.2.71");
    ed.m_targetPort->clear();
    QCOMPARE(ed.firstFreePort("ArtNet", "172.18.2.71"), 0u);
}

/* 060: an output row's own cells are fields: the protocol letter, the IP, the
   universe on the node and the mode edit that output; the short cells say
   their full names on hover. */
void ConnectionsTree_Test::anOutputRowsCellsAreFields()
{
    IOPluginStub *stub = fourPortNode(m_doc);
    stub->m_nameOverride = "ArtNet";
    stub->m_lineNames = QStringList() << "127.0.0.1" << "192.168.20.157" << "172.18.2.126";
    auto reset = qScopeGuard([]() { NetworkRoute::setResolverForTest(nullptr, nullptr); });
    InputOutputMap *iom = m_doc->inputOutputMap();
    const quint32 U3 = 2;
    Universe *u = iom->universe(U3);
    evoms(true);
    iom->loadPatch(U3, showVlanLeg());
    iom->loadPatch(U3, wifiBroadcastLeg());
    QVERIFY2(u->outputPatchesCount() == 2, qPrintable(legDump(u)));

    ConnectionsTree tree(m_doc);
    showUniverseList(tree);
    tree.m_refreshTimer->stop();
    tree.refresh();
    QApplication::processEvents();
    QTreeWidgetItem *row = universeRow(tree.m_tree, U3);
    QVERIFY(row != nullptr && row->childCount() == 2);
    QTreeWidgetItem *leg = row->child(0);
    QCOMPARE(leg->text(COL_PROTO), QString("A"));
    QCOMPARE(leg->toolTip(COL_PROTO), QString("ArtNet"));
    QVERIFY2(leg->toolTip(COL_MODE).isEmpty() == false, "mode tooltip");
    // Spelled out: a lone "S" for Standard read as sACN (bench M10).
    QCOMPARE(leg->text(COL_MODE), leg->toolTip(COL_MODE));
    QVERIFY(leg->text(COL_MODE).size() > 1);
    QVERIFY(tree.isGridCell(tree.m_tree->indexFromItem(leg, COL_IP)));
    QVERIFY(tree.isGridCell(tree.m_tree->indexFromItem(leg, COL_OUTPUT)));
    QVERIFY(tree.isGridCell(tree.m_tree->indexFromItem(leg, COL_PROTO)));

    // Typing an IP in the output row's cell retargets that output.
    const QString id = leg->data(COL_NAME, ROLE_LEGID).toString();
    QString err;
    QVERIFY2(tree.commitCell(U3, COL_IP, "172.18.2.99", &err, id), qPrintable(err));
    QCOMPARE(u->outputPatch(0)->getPluginParameters().value("outputIP").toString(), QString("172.18.2.99"));
    QCOMPARE(u->outputPatchesCount(), 2);

    // So does typing it in Target, the cell that shows it.
    QTreeWidgetItem *again = universeRow(tree.m_tree, U3)->child(0);
    const QString id2 = again->data(COL_NAME, ROLE_LEGID).toString();
    QVERIFY2(tree.commitCell(U3, COL_OUTPUT, "172.18.2.98", &err, id2), qPrintable(err));
    QCOMPARE(u->outputPatch(0)->getPluginParameters().value("outputIP").toString(), QString("172.18.2.98"));
    QCOMPARE(u->outputPatchesCount(), 2);
    QCOMPARE(universeRow(tree.m_tree, U3)->child(0)->text(COL_OUTPUT), QString("172.18.2.98"));
}

namespace {
/* A WLED beside the stub's Art-Net: a second protocol in the same show, for
   the pictures (the plugin directory holds the one stub). */
class ShotWled : public QLCIOPlugin
{
public:
    void init() override {}
    QString name() const override { return QStringLiteral("WLED"); }
    int capabilities() const override { return QLCIOPlugin::Output; }
    QString pluginInfo() const override { return QString(); }
    QStringList outputs() override { return QStringList() << QStringLiteral("WLED (JSON over Wi-Fi)"); }
    bool openOutput(quint32 output, quint32 universe) override
    {
        addToMap(universe, output, Output);     // where its parameters are kept
        return true;
    }
    void closeOutput(quint32 output, quint32 universe) override { removeFromMap(universe, output, Output); }
    bool supportsOutputTargets() const override { return true; }
    void writeUniverse(quint32, quint32, const QByteArray &, bool) override {}
};
}

/* Review 060a: a protocol picked in the P cell of an output that has nowhere
   to send yet opens the pane on that output's row -- it opened on the
   universe's first output, and the pick landed there. */
void ConnectionsTree_Test::aProtocolPickWithNowhereToSendOpensItsOwnRow()
{
    IOPluginStub *stub = fourPortNode(m_doc);
    stub->m_nameOverride = "ArtNet";
    stub->m_lineNames = QStringList() << "127.0.0.1" << "192.168.20.157" << "172.18.2.126";
    m_doc->ioPluginCache()->m_plugins << new ShotWled;    // the cache deletes it
    auto reset = qScopeGuard([]() { NetworkRoute::setResolverForTest(nullptr, nullptr); });
    InputOutputMap *iom = m_doc->inputOutputMap();
    const quint32 U3 = 2;
    Universe *u = iom->universe(U3);
    evoms(true);
    iom->loadPatch(U3, showVlanLeg());                          // 1: Art-Net to a node
    QVERIFY(iom->setOutputPatch(U3, "WLED", "", 0, false, 1));  // 2: a WLED
    u->outputPatch(1)->setPluginParameter("outputIP", "172.18.2.60");
    QVERIFY2(u->outputPatchesCount() == 2, qPrintable(legDump(u)));

    ConnectionsTree tree(m_doc);
    showUniverseList(tree);
    tree.m_refreshTimer->stop();
    tree.refresh();
    QApplication::processEvents();
    const QString first = ConnectionEditor::legIdentity(u, ConnectionEditor::PickLive, 0);
    const QString second = ConnectionEditor::legIdentity(u, ConnectionEditor::PickLive, 1);
    QVERIFY2(first.isEmpty() == false && second.isEmpty() == false && first != second,
             qPrintable(first + " / " + second));

    // Art-Net picked on the WLED's row: nowhere to send yet, so the pane.
    QString err;
    QVERIFY2(tree.commitCell(U3, COL_PROTO, "ArtNet", &err, second), qPrintable(err));
    QVERIFY(tree.m_paneStack->currentWidget() == tree.m_connPane);
    QVERIFY2(tree.m_connPane->legId() == second,
             qPrintable(tree.m_connPane->legId() + " is not " + second));
    QCOMPARE(tree.m_connPane->m_protocolCombo->currentData().toString(), QString("ArtNet"));
    // Nothing applied yet: both outputs as they were.
    QCOMPARE(u->outputPatchesCount(), 2);
    QCOMPARE(u->outputPatch(0)->pluginName(), QString("ArtNet"));
    QCOMPARE(u->outputPatch(0)->getPluginParameters().value("outputIP").toString(), QString("172.18.2.7"));
    QCOMPARE(u->outputPatch(1)->pluginName(), QString("WLED"));

    // The pane already open on output 1: the pick still moves it to its row.
    tree.m_connPane->setLeg(U3, ConnectionEditor::PickLive, 0);
    QVERIFY(tree.m_connPane->legId() == first);
    QVERIFY2(tree.commitCell(U3, COL_PROTO, "ArtNet", &err, second), qPrintable(err));
    QVERIFY2(tree.m_connPane->legId() == second,
             qPrintable(tree.m_connPane->legId() + " is not " + second));
    QCOMPARE(u->outputPatch(1)->pluginName(), QString("WLED"));
}

/* UX-37: in a dark theme a disabled field drew dark text on a dark fill --
   the Connections pane's Send To placeholder, "Universe on the Node" and
   Feedback Address were nearly unreadable. Disabled text and the placeholder
   read at 4.5:1 or better against every fill they sit on, on every dark theme,
   and still dimmer than the enabled text; the light themes keep their
   colours. Shots: the Connection editor with Send To and the node's universe
   disabled, as the native dark palette had it (before) and as the theme gives
   it now (after). */
void ConnectionsTree_Test::darkDisabledAndPlaceholderTextReads()
{
    auto lum = [](const QColor &c) {
        auto lin = [](qreal v) { return v <= 0.03928 ? v / 12.92 : qPow((v + 0.055) / 1.055, 2.4); };
        return 0.2126 * lin(c.redF()) + 0.7152 * lin(c.greenF()) + 0.0722 * lin(c.blueF());
    };
    auto contrast = [&lum](const QColor &a, const QColor &b) {
        const double la = lum(a), lb = lum(b);
        return (qMax(la, lb) + 0.05) / (qMin(la, lb) + 0.05);
    };
    const QPalette before = QApplication::palette();
    QPalette macDark = before;
    macDark.setColor(QPalette::Window, QColor("#1e1e1e"));
    macDark.setColor(QPalette::WindowText, QColor("#dfdfdf"));
    macDark.setColor(QPalette::Base, QColor("#171717"));
    macDark.setColor(QPalette::Text, QColor("#dfdfdf"));
    macDark.setColor(QPalette::AlternateBase, QColor("#8e8e8e"));
    macDark.setColor(QPalette::Button, QColor("#3a3a3a"));
    macDark.setColor(QPalette::ButtonText, QColor("#dfdfdf"));
    macDark.setColor(QPalette::Disabled, QPalette::Text, QColor("#5a5a5a"));
    macDark.setColor(QPalette::Disabled, QPalette::WindowText, QColor("#5a5a5a"));
    macDark.setColor(QPalette::Disabled, QPalette::ButtonText, QColor("#5a5a5a"));
    macDark.setColor(QPalette::PlaceholderText, QColor(223, 223, 223, 90));

    struct Case { const char *name; int theme; QPalette base; };
    const QList<Case> cases = {
        { "default-on-macos-dark", int(App::ThemeDefault), macDark },
        { "tan", int(App::ThemeTan), before },
        { "blue", int(App::ThemeBlue), before },
        { "redshift", int(App::ThemeRedShift), before },
        { "vscode-dark", int(App::ThemeVSCodeDark), before },
    };
    for (const Case &c : cases)
    {
        const QPalette pal = App::themePalette(c.theme, c.base);
        const QPalette::ColorGroup groups[] = { QPalette::Active, QPalette::Inactive, QPalette::Disabled };
        for (QPalette::ColorGroup g : groups)
        {
            const QList<QColor> fills = { pal.color(g, QPalette::Base), pal.color(g, QPalette::AlternateBase),
                                          pal.color(g, QPalette::Window), pal.color(g, QPalette::Button) };
            QList<QPalette::ColorRole> roles = { QPalette::PlaceholderText };
            if (g == QPalette::Disabled)
                roles << QPalette::Text << QPalette::WindowText << QPalette::ButtonText;
            for (QPalette::ColorRole r : roles)
                for (const QColor &f : fills)
                {
                    QColor t = pal.color(g, r);
                    QVERIFY2(t.alpha() == 255, qPrintable(QString("%1: role %2 translucent").arg(c.name).arg(r)));
                    QVERIFY2(contrast(t, f) >= 4.5,
                             qPrintable(QString("%1 group %2 role %3: %4 on %5 is %6:1")
                                        .arg(c.name).arg(g).arg(r).arg(t.name(), f.name()).arg(contrast(t, f))));
                }
        }
        // Still visibly disabled: dimmer than the enabled text.
        QVERIFY2(lum(pal.color(QPalette::Disabled, QPalette::Text)) < lum(pal.color(QPalette::Active, QPalette::Text)),
                 c.name);
    }
    // Light themes keep what they had.
    QCOMPARE(App::themePalette(App::ThemeQLCOriginal, before).color(QPalette::Disabled, QPalette::Text),
             QColor("#8a8a8a"));

    // The editor, as drawn.
    auto reset = qScopeGuard([before]() { QApplication::setPalette(before); });
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    foreach (const QString &when, QStringList() << "before" << "after")
    {
        QApplication::setPalette(when == "before" ? macDark : App::themePalette(App::ThemeVSCodeDark, before));
        ConnectionEditor ed(m_doc, 3);
        ed.m_targetCombo->setEnabled(false);
        ed.m_targetPort->setEnabled(false);
        ed.m_targetPort->setPlaceholderText("A number (15) or 0:0:15");
        ed.show();
        foreach (const QSize &sz, QList<QSize>() << QSize(1024, 640) << QSize(1440, 900) << QSize(1920, 1080))
        {
            ed.resize(sz);
            QApplication::processEvents();
            if (dir.isEmpty() == false)
            {
                QDir().mkpath(dir);
                ed.grab().save(QString("%1/%2-disabled-sendto-dark-%3x%4.png").arg(dir, when)
                               .arg(sz.width()).arg(sz.height()));
            }
        }
    }
}

/* UX review: a disabled push button's text measured 3.2-3.9:1 on vscode-dark,
   blue and redshift. The palette check used Button, but Fusion draws the face
   lighter than Button (a lightened gradient), so it passed against a fill that
   is never drawn. Rendered: a disabled QPushButton's text against the lightest
   face pixel it sits on is 4.6:1 or better on every dark theme, and still
   dimmer than the enabled button's text. */
void ConnectionsTree_Test::darkDisabledButtonTextReads()
{
    auto lum = [](const QColor &c) {
        auto lin = [](qreal v) { return v <= 0.03928 ? v / 12.92 : qPow((v + 0.055) / 1.055, 2.4); };
        return 0.2126 * lin(c.redF()) + 0.7152 * lin(c.greenF()) + 0.0722 * lin(c.blueF());
    };
    auto contrast = [&lum](const QColor &a, const QColor &b) {
        const double la = lum(a), lb = lum(b);
        return (qMax(la, lb) + 0.05) / (qMin(la, lb) + 0.05);
    };
    const QPalette orig = QApplication::palette();
    auto reset = qScopeGuard([orig]() { QApplication::setPalette(orig); });

    struct Case { const char *name; int theme; };
    const QList<Case> cases = { { "vscode-dark", int(App::ThemeVSCodeDark) },
                                { "blue", int(App::ThemeBlue) },
                                { "redshift", int(App::ThemeRedShift) },
                                { "tan", int(App::ThemeTan) } };
    for (const Case &c : cases)
    {
        const QPalette pal = App::themePalette(c.theme, orig);
        QApplication::setPalette(pal);
        qreal seen[2] = { 0, 0 };
        QColor shown[2];
        for (int on = 0; on < 2; on++)
        {
            QPushButton b("Disabled button");
            b.setPalette(pal);
            b.setEnabled(on == 1);
            b.resize(200, 40);
            b.show();
            QApplication::processEvents();
            const QImage img = b.grab().toImage().convertToFormat(QImage::Format_RGB32);
            // The face: the lightest of the interior corners' rows (top and bottom, clear of the text).
            QColor face = img.pixelColor(12, 3);
            for (int y : { 3, 4, 6, 12, img.height() / 2, img.height() - 12, img.height() - 7 })
            {
                const QColor f = img.pixelColor(12, y);
                if (lum(f) > lum(face))
                    face = f;
            }
            // The text: the pixel that differs most from the face, inside the middle third.
            QColor text = face;
            for (int y = 8; y < img.height() - 8; y++)
                for (int x = img.width() / 6; x < img.width() * 5 / 6; x++)
                {
                    const QColor p = img.pixelColor(x, y);
                    if (contrast(p, face) > contrast(text, face))
                        text = p;
                }
            seen[on] = contrast(text, face);
            shown[on] = text;
            if (on == 0)
                QVERIFY2(seen[0] >= 4.6,
                         qPrintable(QString("%1: disabled button text %2 on face %3 is %4:1")
                                    .arg(c.name, text.name(), face.name()).arg(seen[0])));
            else
                QVERIFY2(lum(shown[0]) < lum(shown[1]), c.name);
        }
    }
}

/* evoms, 6208, Default theme on macOS in Dark mode: every other row of the
   By universe list (the empty filler below it too) was a light grey
   (#8e8e8e, the native application palette's AlternateBase) on a #171717
   Base, and the red "⚠ Not connected" and grey "not patched" on it all but
   unreadable. The alternate row is a shade of Base, a few percent lighter,
   on the Default theme over a dark native palette and on every dark theme;
   the light ones are left as they were. Shots: the native palette as it was
   (before) and as the theme gives it now (after), Devices ▸ By universe
   with Show unused universes. */
void ConnectionsTree_Test::darkListsAlternateBySubtleShade()
{
    auto lum = [](const QColor &c) {
        auto lin = [](qreal v) { return v <= 0.03928 ? v / 12.92 : qPow((v + 0.055) / 1.055, 2.4); };
        return 0.2126 * lin(c.redF()) + 0.7152 * lin(c.greenF()) + 0.0722 * lin(c.blueF());
    };
    auto contrast = [&lum](const QColor &a, const QColor &b) {
        const double la = lum(a), lb = lum(b);
        return (qMax(la, lb) + 0.05) / (qMin(la, lb) + 0.05);
    };
    const QColor trouble(220, 90, 90), notPatched(138, 142, 153);   // setUniverseColumns()

    // macOS 26/27, Dark mode: the application palette Qt reads from it.
    const QPalette before = QApplication::palette();
    QPalette macDark = before;
    macDark.setColor(QPalette::Window, QColor("#1e1e1e"));
    macDark.setColor(QPalette::WindowText, QColor("#dfdfdf"));
    macDark.setColor(QPalette::Base, QColor("#171717"));
    macDark.setColor(QPalette::AlternateBase, QColor("#8e8e8e"));
    macDark.setColor(QPalette::Text, QColor("#dfdfdf"));

    struct Case { const char *name; int theme; QPalette base; bool dark; };
    const QList<Case> cases = {
        { "default-on-macos-dark", int(App::ThemeDefault), macDark, true },
        { "tan", int(App::ThemeTan), before, true },
        { "blue", int(App::ThemeBlue), before, true },
        { "redshift", int(App::ThemeRedShift), before, true },
        { "vscode-dark", int(App::ThemeVSCodeDark), before, true },
        { "qlc-original", int(App::ThemeQLCOriginal), before, false },
        { "default-light", int(App::ThemeDefault), before, false },
    };
    for (const Case &c : cases)
    {
        const QPalette pal = App::themePalette(c.theme, c.base);
        const QColor b = pal.color(QPalette::Base), alt = pal.color(QPalette::AlternateBase);
        const QString what = QString("%1: base %2, alternate %3").arg(c.name, b.name(), alt.name());
        if (c.dark)
        {
            QVERIFY2(contrast(b, alt) <= 1.25 && lum(alt) >= lum(b), qPrintable(what));
            foreach (const QColor &bg, QList<QColor>() << b << alt)
            {
                QVERIFY2(contrast(trouble, bg) >= 3.0, qPrintable(what + " (red)"));
                QVERIFY2(contrast(notPatched, bg) >= 3.0, qPrintable(what + " (grey)"));
                QVERIFY2(contrast(pal.color(QPalette::Text), bg) >= 4.5, qPrintable(what + " (text)"));
            }
        }
        else
        {
            // Left as the theme or the system has it.
            const QPalette as = c.theme == int(App::ThemeDefault) ? c.base : pal;
            QCOMPARE(alt, as.color(QPalette::AlternateBase));
            QVERIFY2(contrast(pal.color(QPalette::Text), alt) >= 4.5, qPrintable(what));
        }
    }

    // The view itself, as drawn: its alternate rows are dark.
    keptLegsShow(m_doc);
    auto reset = qScopeGuard([before]() {
        QApplication::setPalette(before);
        NetworkRoute::setResolverForTest(nullptr, nullptr);
    });
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    const QStringList passes = QStringList() << "before" << "after";
    for (const QString &when : passes)
    {
        QApplication::setPalette(when == "before" ? macDark : App::themePalette(App::ThemeDefault, macDark));
        ConnectionsTree tree(m_doc);
        showUniverseList(tree);
        tree.m_refreshTimer->stop();
        foreach (const QSize &sz, QList<QSize>() << QSize(1024, 640) << QSize(1440, 900) << QSize(1920, 1080))
        {
            tree.resize(sz);
            QApplication::processEvents();
            if (dir.isEmpty() == false)
            {
                QDir().mkpath(dir);
                tree.grab().save(QString("%1/%2-by-universe-dark-%3x%4.png").arg(dir, when)
                                 .arg(sz.width()).arg(sz.height()));
            }
            if (when == "before")
                continue;
            // Row 2 (an alternate one).
            QTreeWidgetItem *second = tree.m_tree->topLevelItem(1);
            QVERIFY(second != nullptr);
            const QRect r = tree.m_tree->visualItemRect(second);
            const QImage img = tree.m_tree->viewport()->grab().toImage();
            const qreal dpr = img.devicePixelRatio();
            // At the row's left edge, ahead of its name: the row's own fill.
            const int x = r.left() + 2;
            const QColor px = img.pixelColor(qRound(x * dpr), qRound(r.center().y() * dpr));
            QVERIFY2(lum(px) < 0.05, qPrintable(QString("alternate row drawn %1 at %2x%3")
                                                   .arg(px.name()).arg(sz.width()).arg(sz.height())));
        }
    }
}

/* UX-37 shots, the same on either side of the change: a panel of disabled
   fields, buttons and labels, placeholders and a tooltip, drawn with the
   palette App::themePalette gives a dark theme (and App::toolTipPalette for
   the tip). Run it at the parent and at the fix and compare. */
void ConnectionsTree_Test::darkThemeDisabledTextShots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR is not set");
    QDir().mkpath(dir);
    const QPalette orig = QApplication::palette();
    auto reset = qScopeGuard([orig]() { QApplication::setPalette(orig); });

    struct Case { const char *name; int theme; };
    const QList<Case> cases = { { "vscode-dark", int(App::ThemeVSCodeDark) },
                                { "blue", int(App::ThemeBlue) },
                                { "redshift", int(App::ThemeRedShift) } };
    for (const Case &c : cases)
    {
        const QPalette pal = App::themePalette(c.theme, orig);
        QApplication::setPalette(pal);
        QWidget w;
        w.setPalette(pal);
        QVBoxLayout *lay = new QVBoxLayout(&w);
        QLineEdit *ph = new QLineEdit; ph->setPlaceholderText("Placeholder: a number (15) or 0:0:15");
        QLineEdit *phOff = new QLineEdit; phOff->setPlaceholderText("Disabled placeholder: universe on the node");
        phOff->setEnabled(false);
        QLineEdit *txtOff = new QLineEdit("Disabled text 192.168.1.20"); txtOff->setEnabled(false);
        QCheckBox *cbOff = new QCheckBox("Disabled checkbox"); cbOff->setEnabled(false);
        QPushButton *btnOff = new QPushButton("Disabled button"); btnOff->setEnabled(false);
        QLabel *lblOff = new QLabel("Disabled label: Feedback Address"); lblOff->setEnabled(false);
        QLabel *tip = new QLabel("Tooltip: what this control does", nullptr, Qt::ToolTip);
        tip->setPalette(App::toolTipPalette(pal));
        tip->setAutoFillBackground(true);
        tip->setMargin(4);
        lay->addWidget(ph); lay->addWidget(phOff); lay->addWidget(txtOff);
        lay->addWidget(cbOff); lay->addWidget(btnOff); lay->addWidget(lblOff);
        w.show();
        foreach (const QSize &sz, QList<QSize>() << QSize(1024, 640) << QSize(1440, 900) << QSize(1920, 1080))
        {
            w.resize(sz);
            tip->adjustSize();
            QApplication::processEvents();
            w.grab().save(QString("%1/darktext-%2-panel-%3x%4.png").arg(dir, c.name).arg(sz.width()).arg(sz.height()));
            tip->grab().save(QString("%1/darktext-%2-tooltip-%3x%4.png").arg(dir, c.name).arg(sz.width()).arg(sz.height()));
        }
        delete tip;
    }
}

/* evoms, 6208, dark: "the tooltip is too brief and hard to read". macOS's
   own tooltip palette (Dark mode) is black text on a 25% white wash, and no
   theme reached it; Qt hid a tooltip after about 10 s. Now: a solid panel
   with text at 7:1 or better on every theme (the planted macOS one too),
   lasting while it is pointed at -- a widget's and an item view's row's
   alike, the text unchanged. Shots: Send To's tooltip before and after. */
void ConnectionsTree_Test::tooltipsReadAndStayUp()
{
    auto lum = [](const QColor &c) {
        auto lin = [](qreal v) { return v <= 0.03928 ? v / 12.92 : qPow((v + 0.055) / 1.055, 2.4); };
        return 0.2126 * lin(c.redF()) + 0.7152 * lin(c.greenF()) + 0.0722 * lin(c.blueF());
    };
    auto contrast = [&lum](const QColor &a, const QColor &b) {
        const double la = lum(a), lb = lum(b);
        return (qMax(la, lb) + 0.05) / (qMin(la, lb) + 0.05);
    };
    const QPalette appBefore = QApplication::palette();
    const QPalette tipBefore = QToolTip::palette();
    auto reset = qScopeGuard([appBefore, tipBefore]() {
        QApplication::setPalette(appBefore);
        QToolTip::setPalette(tipBefore);
        QToolTip::hideText();
        NetworkRoute::setResolverForTest(nullptr, nullptr);
    });
    QPalette macDark = appBefore;
    macDark.setColor(QPalette::Window, QColor("#1e1e1e"));
    macDark.setColor(QPalette::WindowText, QColor("#dfdfdf"));
    macDark.setColor(QPalette::Base, QColor("#171717"));
    macDark.setColor(QPalette::AlternateBase, QColor("#8e8e8e"));
    macDark.setColor(QPalette::Text, QColor("#dfdfdf"));
    macDark.setColor(QPalette::ToolTipBase, QColor(255, 255, 255, 63));
    macDark.setColor(QPalette::ToolTipText, QColor("#000000"));

    struct Case { const char *name; int theme; QPalette base; };
    const QList<Case> cases = {
        { "default-on-macos-dark", int(App::ThemeDefault), macDark },
        { "tan", int(App::ThemeTan), appBefore },
        { "blue", int(App::ThemeBlue), appBefore },
        { "qlc-original", int(App::ThemeQLCOriginal), appBefore },
        { "redshift", int(App::ThemeRedShift), appBefore },
        { "vscode-dark", int(App::ThemeVSCodeDark), appBefore },
        { "default", int(App::ThemeDefault), appBefore },
    };
    for (const Case &c : cases)
    {
        const QPalette page = App::themePalette(c.theme, c.base);
        const QPalette tip = App::toolTipPalette(page);
        const QColor b = tip.color(QPalette::ToolTipBase), t = tip.color(QPalette::ToolTipText);
        const QString what = QString("%1: %2 on %3").arg(c.name, t.name(QColor::HexArgb), b.name(QColor::HexArgb));
        QVERIFY2(b.alpha() == 255 && t.alpha() == 255, qPrintable(what));
        QVERIFY2(contrast(b, t) >= 7.0, qPrintable(what));
        QCOMPARE(tip.color(QPalette::WindowText), t);       // a rich-text tooltip's body
        // Of the page's family: dark on a dark page, light on a light one.
        QVERIFY2((lum(b) < 0.18) == (lum(page.color(QPalette::Window)) < 0.18), qPrintable(what));
    }

    // Stays up: a widget's duration, an item view's row re-shown, text as it was.
    AppUtil::installToolTipKeeper();
    keptLegsShow(m_doc);
    ConnectionsTree tree(m_doc);
    showUniverseList(tree);
    tree.m_refreshTimer->stop();
    clickUniverse(tree, 0);
    QComboBox *sendTo = tree.m_connPane->m_targetCombo;
    QVERIFY(sendTo != nullptr && sendTo->isVisible());
    QVERIFY2(sendTo->toolTip().count(QLatin1Char('.')) >= 3, qPrintable(sendTo->toolTip()));   // whole sentences
    {
        QHelpEvent he(QEvent::ToolTip, QPoint(5, 5), sendTo->mapToGlobal(QPoint(5, 5)));
        QApplication::sendEvent(sendTo, &he);
        QApplication::processEvents();
        QCOMPARE(sendTo->toolTipDuration(), AppUtil::toolTipKeepMs());
        QTRY_VERIFY(QToolTip::isVisible());
        QCOMPARE(QToolTip::text(), sendTo->toolTip());
        QToolTip::hideText();
    }
    {
        QTreeWidgetItem *row = universeRow(tree.m_tree, 0);
        const QPoint at = tree.m_tree->visualItemRect(row).center();
        QHelpEvent he(QEvent::ToolTip, at, tree.m_tree->viewport()->mapToGlobal(at));
        QApplication::sendEvent(tree.m_tree->viewport(), &he);
        QApplication::processEvents();
        QApplication::processEvents();
        const QString expected = tree.m_tree->model()->data(tree.m_tree->indexAt(at), Qt::ToolTipRole).toString();
        QVERIFY(expected.isEmpty() == false);
        QTRY_VERIFY(QToolTip::isVisible());
        QCOMPARE(QToolTip::text(), expected);
        QToolTip::hideText();
    }

    // Send To's tooltip as drawn: before (macOS's palette), after (the theme's).
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    const QStringList passes = QStringList() << "before" << "after";
    for (const QString &when : passes)
    {
        const QPalette page = when == "before" ? macDark : App::themePalette(App::ThemeDefault, macDark);
        QApplication::setPalette(page);
        QToolTip::setPalette(when == "before" ? macDark : App::toolTipPalette(page));
        QToolTip::hideText();
        QApplication::processEvents();
        QToolTip::showText(sendTo->mapToGlobal(QPoint(10, 10)), sendTo->toolTip(), sendTo);
        QTRY_VERIFY(QToolTip::isVisible());
        QWidget *label = nullptr;
        foreach (QWidget *w, QApplication::topLevelWidgets())
            if (w->objectName() == QLatin1String("qtooltip_label") && w->isVisible())
                label = w;
        QVERIFY(label != nullptr);
        const QImage img = label->grab().toImage();
        if (dir.isEmpty() == false)
        {
            QDir().mkpath(dir);
            img.save(QString("%1/%2-sendto-tooltip-dark.png").arg(dir, when));
            // In place: the pane with the tooltip over it.
            QImage whole = tree.grab().toImage();
            QPainter p(&whole);
            const QPoint off = tree.mapFromGlobal(label->mapToGlobal(QPoint(0, 0)));
            p.drawImage(off, img);
            p.end();
            whole.save(QString("%1/%2-sendto-tooltip-dark-pane.png").arg(dir, when));
        }
        if (when == "after")
        {
            const qreal dpr = img.devicePixelRatio();
            const QColor fill = img.pixelColor(qRound(3 * dpr), qRound(3 * dpr));
            QVERIFY2(contrast(fill, QToolTip::palette().color(QPalette::ToolTipText)) >= 7.0,
                     qPrintable(fill.name()));
        }
        QToolTip::hideText();
    }
}

/* Review of a1164b8bc, blocker 1: the pane commits on any field. A rename, a
   slot, the passthrough or an input on a universe whose leg is kept for an
   absent interface leave that leg -- its saved interface, its target, the
   show file's patch -- exactly as it was, ask nothing and open nothing. */
void ConnectionsTree_Test::aKeptLegIsLeftAsSavedByAnUnrelatedEdit()
{
    IOPluginStub *stub = keptLegsShow(m_doc);
    auto reset = qScopeGuard([]() { NetworkRoute::setResolverForTest(nullptr, nullptr); });
    InputOutputMap *iom = m_doc->inputOutputMap();
    const QString saved = savedOutputPatches(iom);
    QVERIFY2(saved.contains("10.254.9.126"), qPrintable(saved));

    ConnectionsTree tree(m_doc);
    showUniverseList(tree);
    tree.m_refreshTimer->stop();
    RebindBox no(false);
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    const QString prefix = qEnvironmentVariable("QLC_SHOT_PREFIX", QStringLiteral("after"));
    auto shoot = [&](const QString &what) {
        if (dir.isEmpty())
            return;
        QDir().mkpath(dir);
        foreach (const QSize &sz, QList<QSize>() << QSize(1024, 640) << QSize(1440, 900)
                                                 << QSize(1920, 1080))
        {
            tree.resize(sz);
            QApplication::processEvents();
            tree.grab().save(QString("%1/%2-%3-%4x%5.png").arg(dir, prefix, what)
                             .arg(sz.width()).arg(sz.height()));
        }
        tree.resize(1000, 600);
        QApplication::processEvents();
    };
    for (quint32 id = 0; id < 2; id++)
    {
        clickUniverse(tree, id);
        ConnectionEditor *pane = tree.m_connPane;
        QCOMPARE(pane->universe(), id);
        QCOMPARE(pane->m_protocolCombo->currentData().toString(), QString("ArtNet"));
        if (id == 0)
            shoot("kept-leg-pane");
        pane->m_nameEdit->setText(QString("Renamed %1").arg(id + 1));
        emit pane->m_nameEdit->editingFinished();
        QApplication::processEvents();
        QCOMPARE(iom->universe(id)->name(), QString("Renamed %1").arg(id + 1));
        if (id == 0)
        {
            tree.refresh();
            QApplication::processEvents();
            shoot("kept-leg-after-rename");
        }
        pane->m_slotCombo->setCurrentIndex(pane->m_slotCombo->findData(int(RigOwner::House)));
        QApplication::processEvents();
        QCOMPARE(iom->universeSlotOwner(int(id)), RigOwner::House);
        pane->m_passthrough->toggle();
        QApplication::processEvents();
        if (pane->m_inputCombo->count() > 1)
        {
            pane->m_inputCombo->setCurrentIndex(1);
            QApplication::processEvents();
        }
        QCOMPARE(pane->m_protocolCombo->currentData().toString(), QString("ArtNet"));
    }
    QCOMPARE(no.asked, 0);
    QVERIFY2(stub->m_openOutputs.isEmpty(), "an output was opened");
    for (quint32 id = 0; id < 2; id++)
    {
        OutputPatch *op = iom->outputPatch(id, 0);
        QVERIFY(op != nullptr && op->isPending());
        QCOMPARE(op->outputName(), QString("10.254.9.126"));
    }
    QCOMPARE(iom->outputPatch(0, 0)->getPluginParameters().value("outputIP").toString(),
             QString("192.0.2.77"));
    QCOMPARE(savedOutputPatches(iom), saved);
}

/* A kept broadcast leg is never patched again by itself: an edit of its
   output asks "Send from en0 · 10.254.1.1?" first; Cancel leaves it as
   saved and opens nothing. */
void ConnectionsTree_Test::aBroadcastKeptLegIsPatchedAgainOnlyOnAYes()
{
    IOPluginStub *stub = keptLegsShow(m_doc);
    auto reset = qScopeGuard([]() { NetworkRoute::setResolverForTest(nullptr, nullptr); });
    InputOutputMap *iom = m_doc->inputOutputMap();
    const QString saved = savedOutputPatches(iom);

    ConnectionsTree tree(m_doc);
    showUniverseList(tree);
    tree.m_refreshTimer->stop();
    clickUniverse(tree, 1);
    ConnectionEditor *pane = tree.m_connPane;
    QCOMPARE(pane->m_protocolCombo->currentData().toString(), QString("ArtNet"));
    QCOMPARE(pane->m_targetCombo->currentIndex(), 0);           // Broadcast, as saved
    QVERIFY2(pane->m_interfaceAuto->text().startsWith("Saved on 10.254.9.126 (not on this computer)\n"
                                                      "Will send from: en0 · 10.254.1.1"),
             qPrintable(pane->m_interfaceAuto->text()));
    {
        RebindBox no(false);
        pane->m_transmitMode->setCurrentIndex(pane->m_transmitMode->findText("Full"));
        QApplication::processEvents();
        QTRY_COMPARE(no.asked, 1);
        QVERIFY2(no.text.contains("Send from en0 · 10.254.1.1?") && no.text.contains("broadcast"),
                 qPrintable(no.text));
    }
    QApplication::processEvents();
    QVERIFY(iom->outputPatch(1, 0)->isPending());
    QCOMPARE(iom->outputPatch(1, 0)->outputName(), QString("10.254.9.126"));
    QVERIFY(stub->m_openOutputs.isEmpty());
    QCOMPARE(savedOutputPatches(iom), saved);
    QCOMPARE(pane->m_protocolCombo->currentData().toString(), QString("ArtNet"));

    {
        RebindBox yes(true);
        pane->m_transmitMode->setCurrentIndex(pane->m_transmitMode->findText("Full"));
        QApplication::processEvents();
        QTRY_COMPARE(yes.asked, 1);
    }
    QApplication::processEvents();
    OutputPatch *op = iom->outputPatch(1, 0);
    QVERIFY(op != nullptr && op->isPending() == false);
    QCOMPARE(op->outputName(), QString("10.254.1.1"));
    QVERIFY(op->getPluginParameters().contains("outputIP") == false);
    QCOMPARE(op->getPluginParameters().value("transmitMode").toString(), QString("Full"));
    // The other universe's kept leg: untouched.
    QVERIFY(iom->outputPatch(0, 0)->isPending());
}

/* Review of a1164b8bc, finding 3: patching one kept leg again forgets that
   record only; the universe's other kept records stay as saved. */
void ConnectionsTree_Test::editingOneKeptLegLeavesTheOthers()
{
    IOPluginStub *stub = fourPortNode(m_doc);
    stub->m_nameOverride = "ArtNet";
    stub->m_lineNames = QStringList() << "10.254.1.1";
    officeMac();
    auto reset = qScopeGuard([]() { NetworkRoute::setResolverForTest(nullptr, nullptr); });
    InputOutputMap *iom = m_doc->inputOutputMap();
    Universe *u = iom->universe(2);
    Universe::OfflinePatch mine;
    mine.plugin = stub->name();
    mine.uid = "10.254.9.126";
    mine.params["outputIP"] = "192.0.2.77";
    mine.params["outputUni"] = 1;
    Universe::OfflinePatch other;
    other.plugin = "Some USB Plugin";
    other.uid = "DMX USB Pro 1";
    u->addOfflinePatch(mine);
    u->addOfflinePatch(other);

    ConnectionEditor ed(m_doc, 2);
    QCOMPARE(ed.m_protocolCombo->currentData().toString(), QString("ArtNet"));
    QCOMPARE(ed.m_targetIP->text(), QString("192.0.2.77"));
    QVERIFY2(ed.m_pendingNote->text().contains("Some USB Plugin"), qPrintable(ed.m_pendingNote->text()));
    ed.m_targetIP->setText("10.254.1.77");            // a node on en0's network
    ed.slotTargetTyped();
    ed.m_targetPort->setText("0:0:3");
    {
        RebindBox yes(true);
        QVERIFY2(ed.apply(), qPrintable(ed.error()));
        QCOMPARE(yes.asked, 1);
    }
    const QList<Universe::OfflinePatch> left = u->offlinePatches();
    QCOMPARE(left.count(), 1);
    QCOMPARE(left.first().plugin, QString("Some USB Plugin"));
    QCOMPARE(left.first().uid, QString("DMX USB Pro 1"));
    OutputPatch *op = iom->outputPatch(2, 0);
    QVERIFY(op != nullptr && op->isPending() == false);
    QCOMPARE(op->getPluginParameters().value("outputIP").toString(), QString("10.254.1.77"));
    QCOMPARE(op->getPluginParameters().value("outputUni").toUInt(), quint32(3));
}

/* A show patched on an interface this computer lacks: saved, loaded and
   saved again, then renamed in the pane and saved -- its output patches are
   byte for byte what they were each time. */
void ConnectionsTree_Test::aShowWithAnAbsentInterfaceSavesAsItLoaded()
{
    keptLegsShow(m_doc);
    auto reset = qScopeGuard([]() { NetworkRoute::setResolverForTest(nullptr, nullptr); });
    InputOutputMap *iom = m_doc->inputOutputMap();
    QByteArray xml;
    {
        QBuffer buf(&xml);
        buf.open(QIODevice::WriteOnly);
        QXmlStreamWriter w(&buf);
        w.writeStartDocument();
        QVERIFY(iom->saveXML(&w));
        w.writeEndDocument();
    }
    const QString first = savedOutputPatches(iom);
    QVERIFY2(first.contains("10.254.9.126") && first.contains("192.0.2.77"), qPrintable(first));

    QXmlStreamReader r(xml);
    while (r.readNextStartElement() == false && r.atEnd() == false) {}
    QVERIFY(iom->loadXML(r));
    QVERIFY(iom->outputPatch(0, 0) != nullptr && iom->outputPatch(0, 0)->isPending());
    QCOMPARE(savedOutputPatches(iom), first);

    ConnectionsTree tree(m_doc);
    showUniverseList(tree);
    tree.m_refreshTimer->stop();
    for (quint32 id = 0; id < 2; id++)
    {
        clickUniverse(tree, id);
        tree.m_connPane->m_nameEdit->setText(QString("Stage %1").arg(id + 1));
        emit tree.m_connPane->m_nameEdit->editingFinished();
        QApplication::processEvents();
        QCOMPARE(iom->universe(id)->name(), QString("Stage %1").arg(id + 1));
    }
    QCOMPARE(savedOutputPatches(iom), first);
}

/* Review of a1164b8bc, finding 5 ("couldn't pick ArtNet"): picking Art-Net
   for a universe applies nothing -- no broadcast by default -- until Send
   To says where: an IP, or Broadcast picked from its list. The pick stays on
   screen meanwhile, and stays after a patch the rig network holds. */
/* Bench R4.9 (build 6432), UNCONFIRMED there: in the pane, typing a node's
   IP into Send To with "Universe on the Node:" empty shows the grey hint
   "0:0:0 (first free on that node)" and applies nothing while typing; the
   edit goes in when the field is left (Return / Tab / a click away). */
void ConnectionsTree_Test::benchSendToAppliesWhenLeftAndHintsTheFirstFreePort()
{
    IOPluginStub *stub = fourPortNode(m_doc);
    stub->m_nameOverride = "ArtNet";
    stub->m_lineNames = QStringList() << "10.254.1.1";
    officeMac();                            // this Mac reaches the node's network
    auto reset = qScopeGuard([]() { NetworkRoute::setResolverForTest(nullptr, nullptr); });
    InputOutputMap *iom = m_doc->inputOutputMap();
    ConnectionsTree tree(m_doc);
    showUniverseList(tree);
    tree.m_refreshTimer->stop();
    clickUniverse(tree, 1);
    ConnectionEditor *pane = tree.m_connPane;
    pickProtocol(*pane, "ArtNet");
    QApplication::processEvents();
    QCOMPARE(iom->universe(1)->outputPatchesCount(), 0);
    pane->m_targetPort->clear();
    pane->m_targetIP->clear();
    QTest::keyClicks(pane->m_targetIP, "10.254.1.99");
    QApplication::processEvents();
    QCOMPARE(pane->m_targetIP->text(), QString("10.254.1.99"));
    QCOMPARE(pane->m_targetPort->placeholderText(), QString("0:0:0 (first free on that node)"));
    QCOMPARE(iom->universe(1)->outputPatchesCount(), 0);       // typed: nothing applied yet
    emit pane->m_targetIP->editingFinished();                   // left the field
    QApplication::processEvents();
    QCOMPARE(iom->universe(1)->outputPatchesCount(), 1);
    QCOMPARE(iom->universe(1)->outputPatch(0)->getPluginParameters().value("outputIP").toString(),
             QString("10.254.1.99"));
    QCOMPARE(iom->universe(1)->outputPatch(0)->getPluginParameters().value("outputUni").toUInt(), 0u);
}

void ConnectionsTree_Test::pickingArtNetAppliesNothingUntilSendToSays()
{
    IOPluginStub *stub = fourPortNode(m_doc);
    stub->m_nameOverride = "ArtNet";
    stub->m_lineNames = QStringList() << "10.254.1.1";
    officeMac();
    auto reset = qScopeGuard([this]() {
        NetworkRoute::setResolverForTest(nullptr, nullptr);
        m_doc->inputOutputMap()->setRigNetworks(QStringList());
    });
    InputOutputMap *iom = m_doc->inputOutputMap();
    iom->setRigNetworks(QStringList() << "10.254.9.0/24");      // the show's VLAN, not here

    ConnectionsTree tree(m_doc);
    showUniverseList(tree);
    tree.m_refreshTimer->stop();
    clickUniverse(tree, 3);
    ConnectionEditor *pane = tree.m_connPane;
    QCOMPARE(pane->m_protocolCombo->currentData().toString(), QString());
    pickProtocol(*pane, "ArtNet");
    QApplication::processEvents();
    QCOMPARE(iom->universe(3)->outputPatchesCount(), 0);
    QVERIFY(stub->m_openOutputs.isEmpty());
    QCOMPARE(pane->m_protocolCombo->currentData().toString(), QString("ArtNet"));
    QVERIFY2(pane->m_targetNote->text().startsWith("Nothing is sent until you say where"),
             qPrintable(pane->m_targetNote->text()));

    // Another edit meanwhile goes through; the pick stays, nothing patched.
    pane->m_nameEdit->setText("Wash");
    emit pane->m_nameEdit->editingFinished();
    QApplication::processEvents();
    QCOMPARE(iom->universe(3)->name(), QString("Wash"));
    QCOMPARE(iom->universe(3)->outputPatchesCount(), 0);
    QCOMPARE(pane->m_protocolCombo->currentData().toString(), QString("ArtNet"));

    // Broadcast picked: patched (held here, off the rig network) and shown.
    pane->m_targetCombo->setCurrentIndex(0);
    QApplication::processEvents();
    QCOMPARE(iom->universe(3)->outputPatchesCount(), 1);
    OutputPatch *op = iom->outputPatch(3, 0);
    QVERIFY(op != nullptr && op->plugin() != nullptr && op->plugin()->name() == "ArtNet");
    QVERIFY(op->isHeld());
    QVERIFY(op->getPluginParameters().contains("outputIP") == false);
    QVERIFY(stub->m_openOutputs.isEmpty());
    QCOMPARE(pane->m_protocolCombo->currentData().toString(), QString("ArtNet"));

    // An IP typed: unicast to it.
    iom->setRigNetworks(QStringList());
    clickUniverse(tree, 4);
    pane = tree.m_connPane;
    pickProtocol(*pane, "ArtNet");
    QApplication::processEvents();
    QCOMPARE(iom->universe(4)->outputPatchesCount(), 0);
    pane->m_targetIP->setText("10.254.1.60");
    emit pane->m_targetIP->editingFinished();
    QApplication::processEvents();
    QCOMPARE(iom->universe(4)->outputPatchesCount(), 1);
    QCOMPARE(iom->outputPatch(4, 0)->getPluginParameters().value("outputIP").toString(),
             QString("10.254.1.60"));

    // One on no network here (only the default route reaches it): kept as
    // typed, still shown, nothing opened.
    clickUniverse(tree, 6);
    pane = tree.m_connPane;
    pickProtocol(*pane, "ArtNet");
    QApplication::processEvents();
    pane->m_targetIP->setText("192.0.2.60");
    emit pane->m_targetIP->editingFinished();
    QApplication::processEvents();
    QCOMPARE(iom->universe(6)->outputPatchesCount(), 0);
    QCOMPARE(iom->universe(6)->offlinePatches().count(), 1);
    QCOMPARE(pane->m_protocolCombo->currentData().toString(), QString("ArtNet"));
    QCOMPARE(pane->m_targetIP->text(), QString("192.0.2.60"));
    QCOMPARE(pane->m_targetReach->text(), QString("Not connected"));

    // The window: OK with nowhere to send says so, and patches nothing.
    ConnectionEditor dlg(m_doc, 5);
    pickProtocol(dlg, "ArtNet");
    QVERIFY(dlg.apply() == false);
    QVERIFY2(dlg.error().contains("Send To"), qPrintable(dlg.error()));
    QCOMPARE(iom->universe(5)->outputPatchesCount(), 0);
}

/* Review of c3e4ac31d, finding 1: an IP on no network this computer is on
   ("Not connected": only the default route -- wifi, a VPN -- would carry
   it) opens no output and is kept and saved as typed, for a new leg and a
   live one alike; once an interface on that network is here, the kept-patch
   retry makes it live by itself, aimed as typed. */
void ConnectionsTree_Test::anOffNetworkIpSendsNothingUntilItsNetworkIsHere()
{
    IOPluginStub *stub = fourPortNode(m_doc);
    stub->m_nameOverride = "ArtNet";
    stub->m_lineNames = QStringList() << "10.254.1.1";
    // en0 on 10.254.1.0/24, and the default route through it.
    NetworkRoute::LocalAddress home;
    home.iface = "en0"; home.ip = QHostAddress("10.254.1.1"); home.prefix = 24;
    NetworkRoute::setResolverForTest(
        [home]() { return QList<NetworkRoute::LocalAddress>() << home; },
        [](const QHostAddress &) { return QHostAddress("10.254.1.1"); });
    auto reset = qScopeGuard([]() { NetworkRoute::setResolverForTest(nullptr, nullptr); });
    InputOutputMap *iom = m_doc->inputOutputMap();

    // A new leg.
    ConnectionEditor ed(m_doc, 4);
    pickProtocol(ed, "ArtNet");
    ed.m_targetIP->setText("192.0.2.60");
    ed.slotTargetTyped();
    ed.m_targetPort->setText("0:0:3");
    QCOMPARE(ed.m_targetReach->text(), QString("Not connected"));
    QVERIFY2(ed.m_targetReach->toolTip().contains("sends nothing until this computer is on that network"),
             qPrintable(ed.m_targetReach->toolTip()));
    QVERIFY2(ed.apply(), qPrintable(ed.error()));
    QCOMPARE(iom->universe(4)->outputPatchesCount(), 0);
    QVERIFY2(stub->m_openOutputs.isEmpty(), "an output was opened for a node on no network here");
    QCOMPARE(iom->universe(4)->offlinePatches().count(), 1);
    QCOMPARE(iom->universe(4)->offlinePatches().first().params.value("outputIP").toString(),
             QString("192.0.2.60"));
    QCOMPARE(iom->universe(4)->offlinePatches().first().params.value("outputUni").toUInt(), quint32(3));
    QVERIFY2(savedOutputPatches(iom).contains("192.0.2.60"), qPrintable(savedOutputPatches(iom)));

    // Opened again: shown as kept.
    ConnectionEditor again(m_doc, 4);
    QCOMPARE(again.m_protocolCombo->currentData().toString(), QString("ArtNet"));
    QCOMPARE(again.m_targetIP->text(), QString("192.0.2.60"));
    QCOMPARE(again.m_targetPort->text(), QString("0:0:3"));
    QCOMPARE(again.m_targetReach->text(), QString("Not connected"));

    // A live leg retyped to such a node: it stops, kept, nothing in its place.
    QMap<QString, QVariant> node;
    node.insert("outputIP", "10.254.1.50");
    node.insert("outputUni", 5);
    QVERIFY(iom->setOutputPatch(5, stub->name(), "", 0, false, 0, node));
    stub->m_openOutputs.clear();
    ConnectionEditor live(m_doc, 5);
    QCOMPARE(live.m_targetIP->text(), QString("10.254.1.50"));
    live.m_targetIP->setText("192.0.2.61");
    live.slotTargetTyped();
    QVERIFY2(live.apply(), qPrintable(live.error()));
    QCOMPARE(iom->universe(5)->outputPatchesCount(), 0);
    QVERIFY(stub->m_openOutputs.isEmpty());
    QCOMPARE(iom->universe(5)->offlinePatches().count(), 1);
    QCOMPARE(iom->universe(5)->offlinePatches().first().params.value("outputIP").toString(),
             QString("192.0.2.61"));

    // Nothing reaches them yet: the retry leaves them kept.
    QCOMPARE(iom->retryOfflinePatches(), 0);
    QCOMPARE(iom->universe(4)->outputPatchesCount(), 0);

    // The show network comes up (en5 on 192.0.2.0/24): both go live by
    // themselves, on it, aimed as typed.
    NetworkRoute::LocalAddress show;
    show.iface = "en5"; show.ip = QHostAddress("192.0.2.10"); show.prefix = 24;
    NetworkRoute::setResolverForTest(
        [home, show]() { return QList<NetworkRoute::LocalAddress>() << home << show; },
        [](const QHostAddress &to) {
            return to.isInSubnet(QHostAddress("192.0.2.0"), 24) ? QHostAddress("192.0.2.10")
                                                                : QHostAddress("10.254.1.1");
        });
    stub->m_lineNames << "192.0.2.10";
    QCOMPARE(iom->retryOfflinePatches(), 2);
    OutputPatch *op = iom->outputPatch(4, 0);
    QVERIFY(op != nullptr && op->isPending() == false);
    QCOMPARE(op->output(), quint32(1));
    QCOMPARE(op->getPluginParameters().value("outputIP").toString(), QString("192.0.2.60"));
    QCOMPARE(op->getPluginParameters().value("outputUni").toUInt(), quint32(3));
    QVERIFY(iom->universe(4)->offlinePatches().isEmpty());
    op = iom->outputPatch(5, 0);
    QVERIFY(op != nullptr && op->isPending() == false);
    QCOMPARE(op->output(), quint32(1));
    QCOMPARE(op->getPluginParameters().value("outputIP").toString(), QString("192.0.2.61"));
}

/* Review of c3e4ac31d, finding 2: the kept record the form shows is found
   again when it is applied, never trusted by the index load() saw. The 5 s
   kept-patch retry -- which also runs inside the "Send from...?" box's own
   event loop -- or a show reload can remove or renumber the records before
   it. The form's record is the one changed, the others stay; a record gone
   meanwhile changes nothing and the form shows the universe as it is. */
void ConnectionsTree_Test::aKeptRecordIsFoundAgainWhenApplied()
{
    IOPluginStub *stub = fourPortNode(m_doc);
    stub->m_nameOverride = "ArtNet";
    stub->m_lineNames = QStringList() << "10.254.1.1";
    officeMac();
    auto reset = qScopeGuard([]() { NetworkRoute::setResolverForTest(nullptr, nullptr); });
    InputOutputMap *iom = m_doc->inputOutputMap();
    Universe *u = iom->universe(2);
    Universe::OfflinePatch usb;
    usb.plugin = "Some USB Plugin";
    usb.uid = "DMX USB Pro 1";
    Universe::OfflinePatch mine;
    mine.plugin = stub->name();
    mine.uid = "10.254.9.126";
    mine.line = 1;
    mine.params["outputIP"] = "192.0.2.77";
    mine.params["outputUni"] = 1;
    Universe::OfflinePatch other;
    other.plugin = "Other Plugin";
    other.uid = "Node 2";
    auto uids = [u]() {
        QStringList l;
        foreach (const Universe::OfflinePatch &p, u->offlinePatches())
            l << p.uid;
        return l.join(", ");
    };

    // 1. Unpatched from the form after an earlier record went.
    u->addOfflinePatch(usb);
    u->addOfflinePatch(mine);
    u->addOfflinePatch(other);
    {
        ConnectionEditor ed(m_doc, 2);
        QCOMPARE(ed.m_targetIP->text(), QString("192.0.2.77"));
        u->removeOfflinePatch(0);           // its device came back meanwhile
        pickProtocol(ed, QString());
        QVERIFY2(ed.apply(), qPrintable(ed.error()));
        QCOMPARE(uids(), QString("Node 2"));
    }

    // 2. Patched again: the earlier record goes while "Send from...?" is open.
    u->removeOfflinePatch(0);
    u->addOfflinePatch(usb);
    u->addOfflinePatch(mine);
    u->addOfflinePatch(other);
    {
        ConnectionEditor ed(m_doc, 2);
        QCOMPARE(ed.m_targetIP->text(), QString("192.0.2.77"));
        ed.m_targetIP->setText("10.254.1.77");          // on en0's network
        ed.slotTargetTyped();
        int asked = 0;
        QTimer answer;
        answer.setInterval(5);
        QObject::connect(&answer, &QTimer::timeout, [&]() {
            foreach (QWidget *w, QApplication::topLevelWidgets())
            {
                QMessageBox *box = qobject_cast<QMessageBox *>(w);
                if (box == nullptr || box->objectName() != QLatin1String("rebindConfirm")
                        || box->isVisible() == false)
                    continue;
                ++asked;
                u->removeOfflinePatch(0);   // the retry, in the box's event loop
                foreach (QAbstractButton *b, box->buttons())
                    if (box->buttonRole(b) == QMessageBox::AcceptRole)
                    {
                        b->click();
                        return;
                    }
            }
        });
        answer.start();
        QVERIFY2(ed.apply(), qPrintable(ed.error()));
        answer.stop();
        QCOMPARE(asked, 1);
        QCOMPARE(uids(), QString("Node 2"));
        OutputPatch *op = iom->outputPatch(2, 0);
        QVERIFY(op != nullptr && op->isPending() == false);
        QCOMPARE(op->getPluginParameters().value("outputIP").toString(), QString("10.254.1.77"));
        iom->setOutputPatch(2, QString(), QString(), 0, false, 0);
    }

    // 3. The record itself gone (reconnected, or another show loaded):
    //    nothing changed, the form shows the universe as it is now.
    u->addOfflinePatch(mine);
    {
        ConnectionEditor ed(m_doc, 2);
        QCOMPARE(ed.m_targetIP->text(), QString("192.0.2.77"));
        u->removeOfflinePatch(1);           // "mine", after "Node 2"
        ed.m_targetPort->setText("0:0:4");
        RebindBox yes(true);
        stub->m_openOutputs.clear();
        QVERIFY(ed.apply() == false);
        QVERIFY2(ed.error().contains("changed while this was open"), qPrintable(ed.error()));
        QCOMPARE(yes.asked, 0);
        QCOMPARE(uids(), QString("Node 2"));
        QCOMPARE(u->outputPatchesCount(), 0);
        QVERIFY(stub->m_openOutputs.isEmpty());
        QCOMPARE(ed.m_protocolCombo->currentData().toString(), QString());
    }
}

/* Review of a1164b8bc, finding 4: "Not connected" when no interface this
   computer has now reaches the address -- a line the plugin still lists for
   one that went counts for nothing -- and reachStatus() and autoLine()
   agree, routes included. */
void ConnectionsTree_Test::reachStatusSaysNotConnectedForAVanishedInterface()
{
    NetworkRoute::LocalAddress home;
    home.iface = "en0"; home.ip = QHostAddress("10.254.1.1"); home.prefix = 24;
    NetworkRoute::setResolverForTest(
        [home]() { return QList<NetworkRoute::LocalAddress>() << home; },
        [](const QHostAddress &to) {
            return to.isInSubnet(QHostAddress("10.254.1.0"), 24)
                       || to.isInSubnet(QHostAddress("10.99.0.0"), 16)   // a static route
                   ? QHostAddress("10.254.1.1") : QHostAddress();
        });
    auto reset = qScopeGuard([]() { NetworkRoute::setResolverForTest(nullptr, nullptr); });
    typedef UniversePatcher::Destination D;
    // Art-Net keeps listing an interface that went (artnetplugin.cpp).
    const QStringList lines = QStringList() << "10.254.1.1" << "10.254.9.126";

    const D gone = UniversePatcher::readDestination("10.254.9.50");
    QCOMPARE(UniversePatcher::reachStatus(lines, gone, true), QString("Not connected"));
    QVERIFY(UniversePatcher::autoLine(lines, gone, -1).fallback);

    const D here = UniversePatcher::readDestination("10.254.1.77");
    QCOMPARE(UniversePatcher::reachStatus(lines, here, true), QString());
    QCOMPARE(UniversePatcher::reachStatus(lines, here, false), QString("Not available"));
    QVERIFY(UniversePatcher::autoLine(lines, here, -1).fallback == false);

    const D routed = UniversePatcher::readDestination("10.99.0.5");
    QCOMPARE(UniversePatcher::reachStatus(lines, routed, true), QString());
    QVERIFY(UniversePatcher::autoLine(lines, routed, -1).fallback == false);

    const D nowhere = UniversePatcher::readDestination("192.0.2.77");
    QCOMPARE(UniversePatcher::reachStatus(lines, nowhere, true), QString("Not connected"));
    QVERIFY(UniversePatcher::autoLine(lines, nowhere, -1).fallback);
}

void ConnectionsTree_Test::connectionEditorPatchesANewArtNetUniverse()
{
    IOPluginStub *stub = fourPortNode(m_doc);
    stub->m_nameOverride = "ArtNet";
    InputOutputMap *iom = m_doc->inputOutputMap();
    QCOMPARE(iom->universe(3)->outputPatchesCount(), 0);

    ConnectionEditor ed(m_doc, 3);
    QCOMPARE(ed.m_protocolCombo->currentData().toString(), QString());   // not patched
    QCOMPARE(settingsPage(ed), QString("connPageNone"));

    // Pick the protocol: the lower part becomes Art-Net's, with the node's ports.
    pickProtocol(ed, "ArtNet");
    QCOMPARE(settingsPage(ed), QString("connPageTargets"));
    QCOMPARE(ed.m_interfaceCombo->count(), 4);
    QCOMPARE(ed.m_interfaceCombo->currentIndex(), 0);
    // Broadcast, then the four free ports of "Quad"; any other address is typed.
    QCOMPARE(ed.m_targetCombo->count(), 5);
    QVERIFY(ed.m_targetIP->text().isEmpty());              // empty is broadcast
    QVERIFY(ed.m_targetPort->isEnabled() == false);        // broadcast: its own number
    ed.m_targetCombo->setCurrentIndex(3);                  // Quad port 3
    QCOMPARE(ed.m_targetIP->text(), QString("172.18.2.50"));
    QCOMPARE(ed.m_targetPort->text(), QString("0:0:2"));
    ed.m_transmitMode->setCurrentIndex(ed.m_transmitMode->findText("Full"));

    const QString undoBefore = iom->patchUndo()->summary();
    QVERIFY2(ed.apply(), qPrintable(ed.error()));
    Universe *u = iom->universe(3);
    QCOMPARE(u->outputPatchesCount(), 1);
    OutputPatch *op = u->outputPatch(0);
    QCOMPARE(op->plugin()->name(), QString("ArtNet"));
    QCOMPARE(op->output(), quint32(0));
    QMap<QString, QVariant> pp = op->getPluginParameters();
    QCOMPARE(pp.value("outputIP").toString(), QString("172.18.2.50"));
    QCOMPARE(pp.value("outputUni").toUInt(), quint32(2));
    QCOMPARE(pp.value("transmitMode").toString(), QString("Full"));

    // One undo step takes all of it back.
    QVERIFY(iom->patchUndo()->summary() != undoBefore);
    QVERIFY(iom->patchUndo()->undo());
    QCOMPARE(iom->universe(3)->outputPatchesCount(), 0);

    // An address typed by hand, on another interface.
    ConnectionEditor typed(m_doc, 3);
    pickProtocol(typed, "ArtNet");
    typed.m_interfaceCombo->setCurrentIndex(2);
    typed.m_targetCombo->setCurrentIndex(0);
    typed.m_targetIP->setText("10.1.1.9");
    typed.slotTargetTyped();
    typed.m_targetPort->setText("1:2:3");
    QVERIFY2(typed.m_targetNote->text().contains("10.1.1.9"), qPrintable(typed.m_targetNote->text()));
    QVERIFY2(typed.apply(), qPrintable(typed.error()));
    op = iom->universe(3)->outputPatch(0);
    QCOMPARE(op->output(), quint32(2));
    pp = op->getPluginParameters();
    QCOMPARE(pp.value("outputIP").toString(), QString("10.1.1.9"));
    QCOMPARE(pp.value("outputUni").toUInt(), quint32((1 << 8) | (2 << 4) | 3));
}

void ConnectionsTree_Test::connectionEditorOpensFilledInForAPatchedUniverse()
{
    IOPluginStub *stub = fourPortNode(m_doc);
    stub->m_nameOverride = "ArtNet";
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setOutputPatch(6, stub->name(), "", 1, false, 0));
    OutputPatch *op = iom->universe(6)->outputPatch(0);
    op->setPluginParameter("outputIP", "10.0.0.7");
    op->setPluginParameter("outputUni", 0x23);
    op->setPluginParameter("transmitMode", "Partial");
    QVERIFY(iom->setInputPatch(6, stub->name(), "", 3));
    iom->setUniversePassthrough(6, true);

    ConnectionEditor ed(m_doc, 6, stub->name(), 1);
    QCOMPARE(ed.m_universeCombo->currentData().toUInt(), quint32(6));
    QCOMPARE(ed.m_protocolCombo->currentData().toString(), QString("ArtNet"));
    QCOMPARE(ed.m_interfaceCombo->currentIndex(), 1);
    QCOMPARE(settingsPage(ed), QString("connPageTargets"));
    // The node only that patch names is listed, its port the current one.
    QCOMPARE(ed.m_targetCombo->currentData().toInt(), 0);
    QVERIFY2(ed.m_targetCombo->itemText(ed.m_targetCombo->currentIndex()).endsWith("(current)"),
             qPrintable(ed.m_targetCombo->itemText(ed.m_targetCombo->currentIndex())));
    QCOMPARE(ed.m_targetIP->text(), QString("10.0.0.7"));
    QCOMPARE(ed.m_targetPort->text(), QString("0:2:3"));
    QCOMPARE(ed.m_transmitMode->currentText(), QString("Partial"));
    QCOMPARE(ed.m_inputCombo->currentData(Qt::UserRole).toString(), QString("ArtNet"));
    QCOMPARE(ed.m_inputCombo->currentData(Qt::UserRole + 1).toUInt(), quint32(3));
    QVERIFY(ed.m_artnetInUni->isEnabled());
    QVERIFY(ed.m_midiChannel->isEnabled() == false);              // greyed, not hidden
    QVERIFY(ed.m_passthrough->isChecked());

    // OK with nothing touched changes nothing.
    QVERIFY(ed.apply());
    op = iom->universe(6)->outputPatch(0);
    QCOMPARE(op->output(), quint32(1));
    QCOMPARE(op->getPluginParameters().value("outputIP").toString(), QString("10.0.0.7"));
    QCOMPARE(op->getPluginParameters().value("outputUni").toUInt(), quint32(0x23));
    QVERIFY(iom->universe(6)->inputPatch() != NULL);

    // A port of a listed node, the current one marked when it opens again.
    QVERIFY(iom->setOutputPatch(5, stub->name(), "", 0, false, 0));
    iom->universe(5)->outputPatch(0)->setPluginParameter("outputIP", "172.18.2.50");
    iom->universe(5)->outputPatch(0)->setPluginParameter("outputUni", 1);
    ConnectionEditor again(m_doc, 5);
    QCOMPARE(again.m_targetCombo->currentData().toInt(), 1);
    QVERIFY2(again.m_targetCombo->itemText(again.m_targetCombo->currentIndex()).endsWith("(current)"),
             qPrintable(again.m_targetCombo->itemText(again.m_targetCombo->currentIndex())));

    // Moving it to Not patched unpatches just that leg.
    pickProtocol(again, QString());
    QVERIFY(again.apply());
    QCOMPARE(iom->universe(5)->outputPatchesCount(), 0);
}

void ConnectionsTree_Test::connectionEditorSetsSacnSettings()
{
    IOPluginStub *stub = stubOf(m_doc);
    stub->m_nameOverride = "E1.31";
    InputOutputMap *iom = m_doc->inputOutputMap();

    ConnectionEditor ed(m_doc, 1);
    pickProtocol(ed, "E1.31");
    QCOMPARE(settingsPage(ed), QString("connPageSacn"));
    // The plugin's defaults until it is set: multicast, its own number, 100.
    QVERIFY(ed.m_sacnMulticast->isChecked());
    QCOMPARE(ed.m_sacnUniverse->value(), 2);
    QCOMPARE(ed.m_sacnPriority->value(), 100);

    // Unicast with no address is refused, and nothing changes.
    ed.m_sacnMulticast->setChecked(false);
    QVERIFY(ed.apply() == false);
    QVERIFY(ed.error().contains("Unicast"));
    QCOMPARE(iom->universe(1)->outputPatchesCount(), 0);

    ed.m_sacnIP->setText("192.168.5.20");
    ed.m_sacnUniverse->setValue(17);
    ed.m_sacnPriority->setValue(150);
    ed.m_interfaceCombo->setCurrentIndex(1);
    QVERIFY2(ed.apply(), qPrintable(ed.error()));
    OutputPatch *op = iom->universe(1)->outputPatch(0);
    QVERIFY(op != NULL);
    QCOMPARE(op->output(), quint32(1));
    const QMap<QString, QVariant> pp = op->getPluginParameters();
    QCOMPARE(pp.value("multicast").toInt(), 0);
    QCOMPARE(pp.value("ucastIP").toString(), QString("192.168.5.20"));
    QCOMPARE(pp.value("universe").toInt(), 17);
    QCOMPARE(pp.value("priority").toInt(), 150);
    QVERIFY(pp.contains("outputIP") == false);

    // Opened again, filled in.
    ConnectionEditor again(m_doc, 1);
    QCOMPARE(again.m_protocolCombo->currentData().toString(), QString("E1.31"));
    QCOMPARE(again.m_interfaceCombo->currentIndex(), 1);
    QVERIFY(again.m_sacnMulticast->isChecked() == false);
    QCOMPARE(again.m_sacnIP->text(), QString("192.168.5.20"));
    QCOMPARE(again.m_sacnUniverse->value(), 17);
    QCOMPARE(again.m_sacnPriority->value(), 150);
}

void ConnectionsTree_Test::connectionEditorPatchesAUsbWidget()
{
    IOPluginStub *stub = stubOf(m_doc);
    stub->m_nameOverride = "DMX USB";
    stub->m_linesAreHardware = true;
    stub->m_canConfigure = true;
    InputOutputMap *iom = m_doc->inputOutputMap();

    ConnectionEditor ed(m_doc, 0);
    pickProtocol(ed, "DMX USB");
    // The interface is the device; its own settings window is a button away.
    QCOMPARE(settingsPage(ed), QString("connPageDevice"));
    QVERIFY(ed.m_deviceNote->text().contains("DMX USB"));
    QVERIFY(ed.m_configureButton->isVisibleTo(&ed));
    QCOMPARE(ed.m_configureButton->text(), QString("Configure DMX USB…"));
    const int before = stub->m_configureCalled;
    ed.m_configureButton->click();
    QCOMPARE(stub->m_configureCalled, before + 1);

    ed.m_interfaceCombo->setCurrentIndex(2);
    QVERIFY2(ed.apply(), qPrintable(ed.error()));
    QCOMPARE(iom->universe(0)->outputPatch(0)->plugin()->name(), QString("DMX USB"));
    QCOMPARE(iom->universe(0)->outputPatch(0)->output(), quint32(2));

    // A plugin with nothing to configure has no button.
    stub->m_canConfigure = false;
    ConnectionEditor plain(m_doc, 0);
    QCOMPARE(settingsPage(plain), QString("connPageDevice"));
    QVERIFY(plain.m_configureButton->isVisibleTo(&plain) == false);
}

/* 060: a node port another universe sends to is a warning in the list, not a
   refusal: two universes patched backwards are swapped in two edits. */
void ConnectionsTree_Test::connectionEditorRefusesATakenPortAndChangesNothing()
{
    IOPluginStub *stub = fourPortNode(m_doc);
    stub->m_nameOverride = "ArtNet";
    InputOutputMap *iom = m_doc->inputOutputMap();
    auto setTo = [&](quint32 uni, const QString &ip, int port) {
        iom->universe(uni)->outputPatch(0)->setPluginParameter("outputIP", ip);
        iom->universe(uni)->outputPatch(0)->setPluginParameter("outputUni", port);
    };
    QVERIFY(iom->setOutputPatch(0, stub->name(), "", 0, false, 0));
    QVERIFY(iom->setOutputPatch(1, stub->name(), "", 0, false, 0));
    setTo(0, "172.18.2.62", 1);     // backwards: U1 should go to .61
    setTo(1, "172.18.2.61", 1);

    ConnectionsTree tree(m_doc);
    showUniverseList(tree);
    tree.m_refreshTimer->stop();
    auto warnings = [&](quint32 uni) {
        QString all;
        foreach (const ConnectionsTree::OutputLegCells &l, tree.outputLegCells(iom->universe(uni)))
            all += l.warnings.join(" ");
        return all;
    };
    QVERIFY(warnings(0).isEmpty() && warnings(1).isEmpty());

    ConnectionEditor ed0(m_doc, 0);
    ed0.m_targetIP->setText("172.18.2.61");
    ed0.m_targetPort->setText("1");
    QVERIFY2(ed0.apply(), qPrintable(ed0.error()));          // the clash, between the edits
    QVERIFY2(warnings(0).contains("Universe 2 also sends"), qPrintable(warnings(0)));
    QVERIFY2(warnings(1).contains("Universe 1 also sends"), qPrintable(warnings(1)));

    ConnectionEditor ed1(m_doc, 1);
    ed1.m_targetIP->setText("172.18.2.62");
    ed1.m_targetPort->setText("1");
    QVERIFY2(ed1.apply(), qPrintable(ed1.error()));
    QVERIFY2(warnings(0).isEmpty() && warnings(1).isEmpty(), qPrintable(warnings(0) + warnings(1)));
    QCOMPARE(iom->universe(0)->outputPatch(0)->getPluginParameters().value("outputIP").toString(), QString("172.18.2.61"));
    QCOMPARE(iom->universe(1)->outputPatch(0)->getPluginParameters().value("outputIP").toString(), QString("172.18.2.62"));
}

/****************************************************************************
 * By universe: the patch as columns (the Overview sub-tab's, board Q153)
 ****************************************************************************/

/* The output side (name, Output, P, IP, Mode) comes first and is whole at
   1024x640; the input side (Input, Profile, Feedback, PT) follows to the
   right and is reached by scrolling. */
void ConnectionsTree_Test::byUniverseOutputSideIsWholeAndInputSideScrolls()
{
    IOPluginStub *stub = fourPortNode(m_doc);
    stub->m_nameOverride = "ArtNet";
    stub->m_lineNames = QStringList() << "127.0.0.1" << "172.18.2.17";
    InputOutputMap *iom = m_doc->inputOutputMap();
    const char *names[] = { "U01-Office", "U02-UST", "U03-T2-Ext", "U04-Staff" };
    for (int i = 0; i < 4; i++)
        iom->setUniverseName(i, names[i]);
    ConnectionsTree tree(m_doc);
    for (quint32 u = 0; u < 3; u++)
    {
        QVERIFY(iom->setOutputPatch(u, stub->name(), "", 1, false, 0));
        QVERIFY(tree.applyTarget(u, stub->name(), 1, "172.18.2.50", u));
    }
    tree.m_showUnused->setChecked(false);
    tree.m_byUniverse->setChecked(true);
    tree.show();
    QVERIFY(QTest::qWaitForWindowExposed(&tree));
    tree.m_refreshTimer->stop();
    tree.refresh();

    // Order: the name, then the output side (P, Target, U), then the input side.
    QHeaderView *h = tree.m_tree->header();
    const int order[] = { COL_NAME, COL_PROTO, COL_OUTPUT, COL_U, COL_INPUT, COL_PT };
    for (int i = 0; i < 5; i++)
        QVERIFY2(h->visualIndex(order[i]) < h->visualIndex(order[i + 1]), qPrintable(QString::number(i)));
    QCOMPARE(h->visualIndex(COL_PROTO) + 1, h->visualIndex(COL_OUTPUT));
    QVERIFY(h->visualIndex(COL_PROFILE) > h->visualIndex(COL_U));
    QVERIFY(h->visualIndex(COL_FEEDBACK) > h->visualIndex(COL_U));
    QVERIFY(tree.m_tree->isColumnHidden(COL_IP));
    QVERIFY(tree.m_tree->isColumnHidden(COL_MODE));

    foreach (const QSize &size, QList<QSize>() << QSize(1024, 640) << QSize(1440, 900) << QSize(1920, 1080))
    {
        tree.resize(size);
        for (int i = 0; i < 5; i++)
            QApplication::processEvents();
        QTest::qWait(30);
        const QString at = QString("%1x%2").arg(size.width()).arg(size.height());
        const int vp = tree.m_tree->viewport()->width();
        QCOMPARE(tree.m_tree->horizontalScrollBar()->value(), 0);
        foreach (int c, QList<int>() << COL_NAME << COL_PROTO << COL_OUTPUT << COL_U)
        {
            QVERIFY2(tree.m_tree->isColumnHidden(c) == false, qPrintable(at));
            const int right = h->sectionViewportPosition(c) + h->sectionSize(c);
            QVERIFY2(right <= vp, qPrintable(QString("%1: column %2 ends at %3 of %4 (widths name %5 P %6 target %7 U %8)")
                     .arg(at).arg(c).arg(right).arg(vp).arg(h->sectionSize(COL_NAME))
                     .arg(h->sectionSize(COL_PROTO)).arg(h->sectionSize(COL_OUTPUT))
                     .arg(h->sectionSize(COL_U))));
        }
        // Output is whole (not elided) on the rows shown.
        QVERIFY2(h->sectionSize(COL_OUTPUT) >= qMin(tree.outputColumnNeed(), 220), qPrintable(at));
        // The grid of channels is there when the width allows (1440 and up).
        if (size.width() >= 1440)
            QVERIFY2(tree.m_outScroll->isVisible() && tree.m_outScroll->width() > 100, qPrintable(at));
    }
}

/* The By universe list with every column shown and narrowed, scrolled to
   its right end: the input side on screen, the names (column 0) scrolled
   away under the frozen name column. */
/* The list's width in the scrolled-right tests: narrower than the By
   universe columns all shown (P, Target, U are narrow since bench M10:
   500 px no longer scrolled on every platform's fonts), and still more than
   twice the name, which the frozen name needs. */
static const int kScrolledListWidth = 400;

static QTreeView *scrolledRightByUniverse(Doc *doc, ConnectionsTree &tree)
{
    IOPluginStub *stub = fourPortNode(doc);
    stub->m_nameOverride = "ArtNet";
    stub->m_lineNames = QStringList() << "127.0.0.1" << "172.18.2.17";
    InputOutputMap *iom = doc->inputOutputMap();
    const char *names[] = { "U01-Office", "U02-UST", "U03-T2-Ext", "U04-Staff" };
    for (int i = 0; i < 4; i++)
        iom->setUniverseName(i, names[i]);
    for (quint32 u = 0; u < 3; u++)
    {
        if (iom->setOutputPatch(u, stub->name(), "", 1, false, 0) == false
                || tree.applyTarget(u, stub->name(), 1, "172.18.2.50", u) == false)
            return nullptr;
    }
    foreach (const QString &key, ConnectionsTree::universeColumnKeys())
        tree.setUniverseColumnShown(key, true);
    showUniverseList(tree);
    tree.m_refreshTimer->stop();
    QSplitter *split = tree.m_outerSplit;
    if (split == nullptr)
        return nullptr;
    split->setSizes(QList<int>() << kScrolledListWidth << 1000 - kScrolledListWidth);
    for (int i = 0; i < 5; i++)
        QApplication::processEvents();
    QScrollBar *h = tree.m_tree->horizontalScrollBar();
    h->setValue(h->maximum());
    for (int i = 0; i < 5; i++)
        QApplication::processEvents();
    return tree.m_tree->findChild<QTreeView *>(QStringLiteral("connectionsFrozenName"));
}

/* "keep the universe name visible when scrolling right": By universe, the
   name stays at the list's left edge, row for row, while the input side is
   read; back at the left edge, and in the wiring, the list is as it was. */
void ConnectionsTree_Test::byUniverseNameStaysWhenScrolledRight()
{
    ConnectionsTree tree(m_doc);
    QTreeView *frozen = scrolledRightByUniverse(m_doc, tree);
    QVERIFY(frozen != nullptr);
    QScrollBar *h = tree.m_tree->horizontalScrollBar();
    QVERIFY(h->maximum() > 0);
    QCOMPARE(h->value(), h->maximum());
    QVERIFY(frozen->isVisible());

    QTreeWidgetItem *row = universeRow(tree.m_tree, 1);
    QVERIFY(row != nullptr);
    const QModelIndex name = tree.m_tree->indexFromItem(row, COL_NAME);
    // The list's own name cell has gone off its left edge...
    QVERIFY(tree.m_tree->visualRect(name).left() < 0);
    // ...and the frozen one is at the edge, level with the row, the name whole.
    const QRect cell = frozen->visualRect(name);
    QVERIFY(cell.isValid());
    const QPoint inList = tree.m_tree->viewport()->mapFromGlobal(
        frozen->viewport()->mapToGlobal(cell.center()));
    QVERIFY2(inList.x() >= 0 && inList.x() < tree.m_tree->columnWidth(COL_NAME),
             qPrintable(QString::number(inList.x())));
    QCOMPARE(tree.m_tree->itemAt(inList), row);
    QCOMPARE(frozen->width(), tree.m_tree->columnWidth(COL_NAME));
    QCOMPARE(frozen->indexAt(cell.center()).data().toString(), row->text(COL_NAME));
    QVERIFY(row->text(COL_NAME).contains("U02-UST"));
    for (int c = 1; c < tree.m_tree->columnCount(); c++)
        QVERIFY2(frozen->isColumnHidden(c), qPrintable(QString::number(c)));

    // Scrolled down, it follows; the periodic rebuild keeps both.
    tree.resize(1000, 150);
    tree.m_outerSplit->setSizes(QList<int>() << kScrolledListWidth << 1000 - kScrolledListWidth);
    for (int i = 0; i < 5; i++)
        QApplication::processEvents();
    QVERIFY(h->maximum() > 0);
    h->setValue(h->maximum());
    QScrollBar *v = tree.m_tree->verticalScrollBar();
    if (v->maximum() > 0)
    {
        v->setValue(v->maximum());
        QApplication::processEvents();
        QCOMPARE(frozen->verticalScrollBar()->value(), v->value());
    }
    const int side = h->value();
    tree.refresh();
    for (int i = 0; i < 5; i++)
        QApplication::processEvents();
    QCOMPARE(h->value(), side);
    QVERIFY(frozen->isVisible());
    QCOMPARE(frozen->verticalScrollBar()->value(), v->value());
    row = universeRow(tree.m_tree, 3);
    QVERIFY(row != nullptr);
    tree.m_tree->scrollTo(tree.m_tree->indexFromItem(row, COL_NAME));   // as a key or click does
    QApplication::processEvents();
    QCOMPARE(h->value(), side);
    const QRect last = frozen->visualRect(tree.m_tree->indexFromItem(row, COL_NAME));
    QCOMPARE(last.top(), tree.m_tree->visualItemRect(row).top());

    // Back at the left edge it is not needed; the wiring has none.
    h->setValue(0);
    QApplication::processEvents();
    QVERIFY(frozen->isVisible() == false);
    h->setValue(h->maximum());
    QApplication::processEvents();
    QVERIFY(frozen->isVisible());
    tree.m_byUniverse->setChecked(false);
    tree.refresh();
    for (int i = 0; i < 5; i++)
        QApplication::processEvents();
    h->setValue(h->maximum());
    QApplication::processEvents();
    QVERIFY(frozen->isVisible() == false);
}

/* The frozen name is the row's own: a click selects that row (Ctrl adds,
   in the order picked), a double-click renames it where it is seen, and the
   list never moves sideways for either. */
void ConnectionsTree_Test::clickingTheFrozenNameSelectsItsRow()
{
    ConnectionsTree tree(m_doc);
    QTreeView *frozen = scrolledRightByUniverse(m_doc, tree);
    QVERIFY(frozen != nullptr);
    QVERIFY(frozen->isVisible());
    QScrollBar *h = tree.m_tree->horizontalScrollBar();
    const int side = h->value();

    QTreeWidgetItem *two = universeRow(tree.m_tree, 1);
    QTreeWidgetItem *one = universeRow(tree.m_tree, 0);
    QVERIFY(two != nullptr && one != nullptr);
    const QPoint atTwo = frozen->visualRect(tree.m_tree->indexFromItem(two, COL_NAME)).center();
    const QPoint atOne = frozen->visualRect(tree.m_tree->indexFromItem(one, COL_NAME)).center();
    QTest::mouseClick(frozen->viewport(), Qt::LeftButton, Qt::NoModifier, atTwo);
    QApplication::processEvents();
    QCOMPARE(tree.m_tree->currentItem(), two);
    QVERIFY(two->isSelected());
    QCOMPARE(h->value(), side);
    QTest::mouseClick(frozen->viewport(), Qt::LeftButton, Qt::ControlModifier, atOne);
    QApplication::processEvents();
    QVERIFY(one->isSelected() && two->isSelected());
    QCOMPARE(tree.orderedSelectedUniverses(), QList<quint32>({ 1, 0 }));
    QCOMPARE(h->value(), side);

    // The keyboard stays with the list: Down goes to the row below.
    QTest::mouseClick(frozen->viewport(), Qt::LeftButton, Qt::NoModifier, atOne);
    QApplication::processEvents();
    QCOMPARE(tree.m_tree->currentItem(), one);
    QTest::keyClick(tree.m_tree, Qt::Key_Down);
    QApplication::processEvents();
    QCOMPARE(tree.m_tree->currentItem(), tree.m_tree->itemBelow(one));
    QCOMPARE(h->value(), side);

    // A double-click on the name renames it, in the frozen column.
    QVERIFY(two->flags() & Qt::ItemIsEditable);
    {
        /* As doubleClickRow() does, on the frozen name: the whole sequence
           a hand makes, sent as it is. */
        QWidget *vp = frozen->viewport();
        const QPointF global = vp->mapToGlobal(QPointF(atTwo));
        auto send = [vp, atTwo, global](QEvent::Type type, Qt::MouseButtons held) {
            QMouseEvent ev(type, QPointF(atTwo), global, Qt::LeftButton, held, Qt::NoModifier);
            QApplication::sendEvent(vp, &ev);
        };
        send(QEvent::MouseButtonPress, Qt::LeftButton);
        send(QEvent::MouseButtonRelease, Qt::NoButton);
        send(QEvent::MouseButtonPress, Qt::LeftButton);
        send(QEvent::MouseButtonDblClick, Qt::LeftButton);
        send(QEvent::MouseButtonRelease, Qt::NoButton);
        QApplication::processEvents();
    }
    auto frozenEditor = [frozen]() -> QLineEdit * {
        foreach (QLineEdit *e, frozen->viewport()->findChildren<QLineEdit *>())
            if (e->isVisible())
                return e;
        return nullptr;
    };
    QTRY_VERIFY(frozenEditor() != nullptr);
    QVERIFY2(frozenEditor()->text().startsWith("2:"), qPrintable(frozenEditor()->text()));
    QTest::keyClick(frozenEditor(), Qt::Key_Escape);
    QTRY_VERIFY(frozenEditor() == nullptr);
    QApplication::processEvents();
    QCOMPARE(h->value(), side);
}

/* A right-click on the frozen name is the row's own menu. */
void ConnectionsTree_Test::contextMenuOnTheFrozenName()
{
    ConnectionsTree tree(m_doc);
    QTreeView *frozen = scrolledRightByUniverse(m_doc, tree);
    QVERIFY(frozen != nullptr);
    QVERIFY(frozen->isVisible());
    QScrollBar *h = tree.m_tree->horizontalScrollBar();
    const int side = h->value();
    QTreeWidgetItem *two = universeRow(tree.m_tree, 1);
    QVERIFY(two != nullptr);
    const QPoint at = frozen->visualRect(tree.m_tree->indexFromItem(two, COL_NAME)).center();

    QStringList seen;
    QTimer::singleShot(0, [&seen]() {
        QMenu *m = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        if (m == NULL)
            return;
        foreach (QAction *a, m->actions())
            seen << a->text();
        m->close();
    });
    QWidget *vp = frozen->viewport();
    QTest::mousePress(vp, Qt::RightButton, Qt::NoModifier, at);
    QContextMenuEvent ev(QContextMenuEvent::Mouse, at, vp->mapToGlobal(at));
    QApplication::sendEvent(vp, &ev);
    QTest::mouseRelease(vp, Qt::RightButton, Qt::NoModifier, at);
    QApplication::processEvents();
    QVERIFY2(seen.contains("Patch List for U2…"), qPrintable(seen.join(" | ")));
    QVERIFY2(seen.contains("Rename Universe…"), qPrintable(seen.join(" | ")));
    QCOMPARE(h->value(), side);

    // The header's right-click is the list's: the columns to show.
    QStringList columns;
    QTimer::singleShot(0, [&columns]() {
        QMenu *m = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        if (m == NULL)
            return;
        foreach (QAction *a, m->actions())
            columns << a->text();
        m->close();
    });
    QWidget *hv = frozen->header()->viewport();
    QContextMenuEvent hev(QContextMenuEvent::Mouse, QPoint(4, 4), hv->mapToGlobal(QPoint(4, 4)));
    QApplication::sendEvent(hv, &hev);
    QApplication::processEvents();
    QVERIFY2(columns.contains("Input"), qPrintable(columns.join(" | ")));
}

void ConnectionsTree_Test::byUniverseColumnsShowHideAndAreRemembered()
{
    ConnectionsTree tree(m_doc);
    QCOMPARE(tree.m_tree->columnCount(), 12);

    // The wiring has none of them, and no Columns button.
    tree.m_byUniverse->setChecked(false);
    for (int c = COL_OUTPUT; c <= COL_PROTO; c++)
        QVERIFY2(tree.m_tree->isColumnHidden(c), qPrintable(QString::number(c)));
    QVERIFY(tree.m_columnsButton->isVisibleTo(&tree) == false);

    // By universe, by default: the fields a patch is set up with.
    tree.m_byUniverse->setChecked(true);
    QVERIFY(tree.m_columnsButton->isVisibleTo(&tree));
    QVERIFY(tree.m_tree->isColumnHidden(COL_OUTPUT) == false);
    // P, Target and U (bench M10); IP is Target now, Mode opt-in.
    QVERIFY(tree.m_tree->isColumnHidden(COL_IP));
    QVERIFY(tree.m_tree->isColumnHidden(COL_U) == false);
    QVERIFY(tree.m_tree->isColumnHidden(COL_PROTO) == false);
    QVERIFY(tree.m_tree->isColumnHidden(COL_MODE));
    QVERIFY(tree.m_tree->isColumnHidden(COL_INPUT) == false);
    QVERIFY(tree.m_tree->isColumnHidden(COL_PROFILE));
    QVERIFY(tree.m_tree->isColumnHidden(COL_FEEDBACK));
    QVERIFY(tree.m_tree->isColumnHidden(COL_PT) == false);

    // The header's right-click: a tick per column, named as the header.
    QStringList seen;
    QTimer::singleShot(0, [&seen]() {
        QMenu *m = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        if (m == NULL)
            return;
        foreach (QAction *a, m->actions())
        {
            seen << a->text();
            if (a->text() == "Feedback")
                a->trigger();               // show Feedback
            else if (a->text() == "PT")
                a->trigger();               // hide PT
        }
        m->close();
    });
    tree.slotHeaderMenu(QPoint(5, 5));
    QApplication::processEvents();
    // P and Target are always there (in Detail's place), IP never: not offered.
    QCOMPARE(seen, QStringList() << "U" << "Mode" << "Input"
                                 << "Profile" << "Feedback" << "PT");
    QVERIFY(tree.m_tree->isColumnHidden(COL_FEEDBACK) == false);
    QVERIFY(tree.m_tree->isColumnHidden(COL_PT));

    // Remembered: another list opens with the same.
    ConnectionsTree again(m_doc);
    QVERIFY(again.m_byUniverse->isChecked());
    QVERIFY(again.m_tree->isColumnHidden(COL_FEEDBACK) == false);
    QVERIFY(again.m_tree->isColumnHidden(COL_PT));
    QVERIFY(again.m_tree->isColumnHidden(COL_MODE));

    // The Columns button is the same menu.
    QMenu menu;
    again.fillColumnsMenu(&menu);
    QCOMPARE(menu.actions().count(), 6);
    QVERIFY(menu.actions().at(4)->isChecked());         // Feedback
    QVERIFY(menu.actions().at(5)->isChecked() == false); // PT

    // Even taken off in a saved list, P and Target stay; Detail is not
    // shown, and P then Target stand where it was, beside the name.
    QSettings().setValue(QStringLiteral("connections/universeColumns2"), QStringList() << "ip");
    again.applyUniverseColumns();
    QVERIFY(again.m_tree->isColumnHidden(COL_OUTPUT) == false);
    QVERIFY(again.m_tree->isColumnHidden(COL_PROTO) == false);
    QVERIFY(again.m_tree->isColumnHidden(COL_IP));
    QVERIFY(again.m_tree->isColumnHidden(COL_DETAIL));
    QCOMPARE(again.m_tree->header()->visualIndex(COL_PROTO), 1);
    QCOMPARE(again.m_tree->header()->visualIndex(COL_OUTPUT), 2);

    // The wiring's header has no columns to choose; Detail is back, second.
    again.m_byUniverse->setChecked(false);
    QVERIFY(again.m_tree->isColumnHidden(COL_DETAIL) == false);
    QCOMPARE(again.m_tree->header()->visualIndex(COL_DETAIL), 1);
    QCOMPARE(again.m_tree->header()->visualIndex(COL_OUTPUT), COL_OUTPUT);
    bool opened = false;
    QTimer::singleShot(0, [&opened]() {
        if (QMenu *m = qobject_cast<QMenu *>(QApplication::activePopupWidget()))
        {
            opened = true;
            m->close();
        }
    });
    again.slotHeaderMenu(QPoint(5, 5));
    QApplication::processEvents();
    QVERIFY(opened == false);
}

void ConnectionsTree_Test::byUniverseColumnsReadThePatch()
{
    IOPluginStub *stub = fourPortNode(m_doc);
    stub->m_nameOverride = "ArtNet";
    InputOutputMap *iom = m_doc->inputOutputMap();
    // Universe 1: a node's port, Full; listening on its input universe 5;
    // passthrough.
    QVERIFY(iom->setOutputPatch(0, stub->name(), "", 1, false, 0));
    OutputPatch *op = iom->universe(0)->outputPatch(0);
    op->setPluginParameter("outputIP", "172.18.2.50");
    op->setPluginParameter("outputUni", 0x12);
    op->setPluginParameter("transmitMode", "Full");
    QVERIFY(iom->setInputPatch(0, stub->name(), "", 2));
    iom->universe(0)->inputPatch()->setPluginParameter("inputUni", 5);
    iom->setUniversePassthrough(0, true);
    // Universe 3: feedback to a node. (On a universe of its own: a plugin
    // keeps one output's parameters per universe, which the output and the
    // feedback would share.)
    QVERIFY(iom->setOutputPatch(2, stub->name(), "", 3, true));
    iom->universe(2)->feedbackPatch()->setPluginParameter("outputIP", "10.0.0.9");
    iom->universe(2)->feedbackPatch()->setPluginParameter("outputUni", 3);
    // Universe 2: broadcast, the default mode, nothing else.
    QVERIFY(iom->setOutputPatch(1, stub->name(), "", 0, false, 0));

    ConnectionsTree tree(m_doc);
    showUniverseList(tree);
    tree.m_refreshTimer->stop();

    QTreeWidgetItem *one = universeRow(tree.m_tree, 0);
    QVERIFY(one != NULL);
    // P the protocol, Target where it goes, U the universe on the node.
    QCOMPARE(one->text(COL_PROTO), QString("A"));
    QCOMPARE(one->text(COL_OUTPUT), QString("172.18.2.50"));
    QCOMPARE(one->text(COL_IP), QString("172.18.2.50"));
    QCOMPARE(one->text(COL_U), QString("0:1:2"));
    QCOMPARE(one->text(COL_MODE), QString("Full"));
    QCOMPARE(one->text(COL_INPUT), QString("ArtNet · %1 · universe 5").arg(stub->inputs().at(2)));
    QCOMPARE(one->text(COL_PROFILE), QString());
    QCOMPARE(one->text(COL_FEEDBACK), QString());
    QCOMPARE(one->text(COL_PT), QString("on"));
    QTreeWidgetItem *three = universeRow(tree.m_tree, 2);
    QVERIFY(three != NULL);
    QCOMPARE(three->text(COL_FEEDBACK), QString("ArtNet · %1 → 10.0.0.9 · 0:0:3")
                                            .arg(stub->outputs().at(3)));
    QCOMPARE(three->text(COL_OUTPUT), QString("not patched"));   // feedback only

    QTreeWidgetItem *two = universeRow(tree.m_tree, 1);
    QVERIFY(two != NULL);
    // No port address set: Art-Net's is the universe's own number.
    QCOMPARE(two->text(COL_OUTPUT), QString("broadcast"));
    QCOMPARE(two->text(COL_IP), QString("broadcast"));
    QCOMPARE(two->text(COL_U), QString("1"));      // in Target no longer: said here
    QCOMPARE(two->text(COL_MODE), QString("Standard"));
    QCOMPARE(two->text(COL_INPUT), QString());
    QCOMPARE(two->text(COL_FEEDBACK), QString());
    QCOMPARE(two->text(COL_PT), QString());

    // A double-click on a column the grid doesn't edit opens no window (a
    // patch cell is edited in place: byUniverseCellsEditThePatch).
    tree.m_byUniverse->blockSignals(true);   // keep the columns as they are
    QSettings().setValue(QStringLiteral("connections/universeColumns2"),
                         QStringList() << "ip" << "mode");
    tree.applyUniverseColumns();
    tree.m_byUniverse->blockSignals(false);
    QVERIFY(one->flags() & Qt::ItemIsEditable);              // the name only
    QVERIFY(tree.m_tree->itemDelegateForColumn(COL_IP) != tree.m_tree->itemDelegate());
    EditorSpy spy;
    tree.slotItemDoubleClicked(one, COL_DETAIL);
    QApplication::processEvents();
    QCOMPARE(spy.opened, 0);

    // A change of patch shows at the next rebuild.
    op->setPluginParameter("transmitMode", "Partial");
    tree.refresh();
    QCOMPARE(universeRow(tree.m_tree, 0)->text(COL_MODE), QString("Partial"));
}

void ConnectionsTree_Test::severalSelectedTakeOneTransmitMode()
{
    IOPluginStub *stub = fourPortNode(m_doc);
    stub->m_nameOverride = "ArtNet";
    InputOutputMap *iom = m_doc->inputOutputMap();
    for (quint32 u = 0; u < 3; u++)
        QVERIFY(iom->setOutputPatch(u, stub->name(), "", 0, false, 0));
    iom->universe(2)->outputPatch(0)->setPluginParameter("transmitMode", "Partial");

    ConnectionsTree tree(m_doc);
    showUniverseList(tree);
    tree.m_refreshTimer->stop();
    clickUniverse(tree, 0);
    clickUniverse(tree, 1, Qt::ControlModifier);

    // Offered for the selection, by count, Art-Net's three modes.
    QStringList modes;
    QTimer::singleShot(0, [&modes]() {
        QMenu *m = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        if (m == NULL)
            return;
        foreach (QAction *a, m->actions())
        {
            if (a->menu() != NULL && a->text() == "Transmit Mode of 2 Selected Universes")
            {
                foreach (QAction *sub, a->menu()->actions())
                    modes << sub->text();
            }
        }
        m->close();
    });
    tree.slotContextMenu(tree.m_tree->visualItemRect(universeRow(tree.m_tree, 0)).center());
    QApplication::processEvents();
    QCOMPARE(modes, QStringList() << "Standard" << "Full" << "Partial");

    tree.setTransmitModeOn(tree.orderedSelectedUniverses(), "Full");
    QCOMPARE(iom->universe(0)->outputPatch(0)->getPluginParameters().value("transmitMode").toString(),
             QString("Full"));
    QCOMPARE(iom->universe(1)->outputPatch(0)->getPluginParameters().value("transmitMode").toString(),
             QString("Full"));
    // Not selected: as it was.
    QCOMPARE(iom->universe(2)->outputPatch(0)->getPluginParameters().value("transmitMode").toString(),
             QString("Partial"));

    // One undo step puts both back.
    QVERIFY(iom->patchUndo()->undo());
    QVERIFY(iom->universe(0)->outputPatch(0)->getPluginParameters().contains("transmitMode") == false);
    QVERIFY(iom->universe(1)->outputPatch(0)->getPluginParameters().contains("transmitMode") == false);
}

void ConnectionsTree_Test::connectionEditorSetsAMidiInputsChannel()
{
    IOPluginStub *stub = stubOf(m_doc);
    stub->m_nameOverride = "MIDI";
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setInputPatch(0, stub->name(), "", 1));

    // No channel set: the plugin's default for an input, every channel.
    {
        ConnectionEditor ed(m_doc, 0);
        QVERIFY(ed.m_midiChannel->isEnabled());
        QCOMPARE(ed.m_midiChannel->currentText(), QString("All channels"));
    }
    // The plugin numbers channels 0-15, 16 for all of them.
    iom->universe(0)->inputPatch()->setPluginParameter("midichannel", 4);
    {
        ConnectionEditor ed(m_doc, 0);
        QCOMPARE(ed.m_midiChannel->currentText(), QString("Channel 5"));
        ed.m_midiChannel->setCurrentIndex(ed.m_midiChannel->findText("Channel 1"));
        QVERIFY2(ed.apply(), qPrintable(ed.error()));
    }
    QCOMPARE(iom->universe(0)->inputPatch()->getPluginParameters().value("midichannel").toInt(), 0);
    {
        ConnectionEditor ed(m_doc, 0);
        ed.m_midiChannel->setCurrentIndex(ed.m_midiChannel->findText("All channels"));
        QVERIFY2(ed.apply(), qPrintable(ed.error()));
    }
    QCOMPARE(iom->universe(0)->inputPatch()->getPluginParameters().value("midichannel").toInt(), 16);

    // By universe says the same.
    ConnectionsTree tree(m_doc);
    showUniverseList(tree);
    QVERIFY2(universeRow(tree.m_tree, 0)->text(COL_INPUT).endsWith(" · all channels"),
             qPrintable(universeRow(tree.m_tree, 0)->text(COL_INPUT)));
}

/* 0.3.1 (k): the profile cell had only Edit; QLC+ 4 also made and deleted
   profiles there (InputOutputPatchEditor's Add and Remove, dropped when the
   profile tree became a cell). New… and Delete are back beside Edit: a new
   profile is saved in the user's folder and used by the universe; Delete
   removes its file and the universe has none. */
void ConnectionsTree_Test::inputProfilesCanBeMadeAndDeleted()
{
    QTemporaryDir home;
    QVERIFY(home.isValid());
    // The user's profile folder is under the home folder: a scratch one
    // (HOME; USERPROFILE on Windows), never the real one.
    const QByteArray oldHome = qgetenv("HOME");
    const QByteArray oldProfile = qgetenv("USERPROFILE");
    qputenv("HOME", home.path().toUtf8());
    qputenv("USERPROFILE", home.path().toUtf8());
    const auto restore = qScopeGuard([oldHome, oldProfile]() {
        qputenv("HOME", oldHome);
        if (oldProfile.isEmpty())
            qunsetenv("USERPROFILE");
        else
            qputenv("USERPROFILE", oldProfile);
    });

    IOPluginStub *stub = stubOf(m_doc);
    InputOutputMap *ioMap = m_doc->inputOutputMap();
    QVERIFY(ioMap->setInputPatch(0, stub->name(), QString(), 0));

    InputOutputPatchEditor ed(nullptr, 0, ioMap, m_doc);
    // The input's row carries the profile cell: list, Edit, New…, Delete.
    QWidget *cell = nullptr;
    QTreeWidget *map = ed.findChild<QTreeWidget *>("m_mapTree");
    QVERIFY(map != nullptr);
    for (QTreeWidgetItemIterator it(map); *it != nullptr; ++it)
        if (QWidget *w = map->itemWidget(*it, 5))
            cell = w;
    QVERIFY2(cell != nullptr, "the patched input's row has its profile cell");
    QPushButton *newBtn = cell->findChild<QPushButton *>("profileNew");
    QPushButton *delBtn = cell->findChild<QPushButton *>("profileDelete");
    QVERIFY(newBtn != nullptr && cell->findChild<QPushButton *>("profileEdit") != nullptr);
    QVERIFY(delBtn != nullptr);
    QVERIFY(newBtn->isEnabled());
    QVERIFY(!delBtn->isEnabled());      // None chosen: nothing to delete

    // New…: what the editor made, saved in the user's folder, and used.
    QLCInputProfile made;
    made.setManufacturer("Test Works");
    made.setModel("Pad 8");
    made.setType(QLCInputProfile::MIDI);
    const QString name = ed.addInputProfile(&made);
    QCOMPARE(name, made.name());
    const QString file = InputOutputMap::userProfileDirectory().absoluteFilePath("TestWorks-Pad8.qxi");
    QVERIFY2(QFile::exists(file), qPrintable(file));
#if !defined(Q_OS_WIN)
    // Windows' user folder is %APPDATA%, which a test can't move.
    QVERIFY(QFileInfo(file).canonicalFilePath().startsWith(QFileInfo(home.path()).canonicalFilePath()));
#endif
    QVERIFY(ioMap->profile(name) != nullptr);
    QCOMPARE(ioMap->inputPatch(0)->profileName(), name);
    QVERIFY(ioMap->profileNames().contains(name));

    // Edit, and a device plugged in or pulled meanwhile: the list is filled
    // again under the editor, and OK went on with a row that was gone.
    ed.fillMappingTree();
    QPushButton *editBtn = nullptr;
    for (QTreeWidgetItemIterator it(map); *it != nullptr; ++it)
        if (QWidget *w = map->itemWidget(*it, 5))
            editBtn = w->findChild<QPushButton *>("profileEdit");
    QVERIFY(editBtn != nullptr && editBtn->isEnabled());
    bool edited = false;
    QTimer::singleShot(0, &ed, [stub, &edited]() {
        QDialog *editor = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        if (editor == nullptr)
            return;
        edited = true;
        emit stub->configurationChanged();
        QTimer::singleShot(50, editor, &QDialog::accept);
    });
    editBtn->click();
    QVERIFY(edited);
    QCOMPARE(ioMap->inputPatch(0)->profileName(), name);

    // Delete: the file, the profile, and the universe's use of it.
    QVERIFY(ed.deleteInputProfile(name, false));
    QVERIFY(!QFile::exists(file));
    QVERIFY(ioMap->profile(name) == nullptr);
    QVERIFY(ioMap->inputPatch(0)->profileName() != name);
    QVERIFY(!ed.deleteInputProfile(name, false));   // gone already
}

/****************************************************************************
 * Patching simpler: the interface, the universe, Send To; By universe
 ****************************************************************************/

namespace
{
/* A console with a show network (en5 172.18.2.138/24), a house network
   (en0 192.168.1.20/24, the default route) and loopback; an Art-Net-like
   plugin with a line on each. 10.50.0.0/16 is routed out of en5 (a
   router on the show network). Nothing is sent anywhere. */
IOPluginStub *networkMachine(Doc *doc)
{
    IOPluginStub *stub = static_cast<IOPluginStub *>(doc->ioPluginCache()->plugins().at(0));
    stub->m_nameOverride = "ArtNet";
    stub->m_supportsTargets = true;
    stub->m_lineNames = QStringList() << "127.0.0.1" << "172.18.2.138" << "192.168.1.20";
    stub->m_lineDescriptions[0] = "lo0";
    stub->m_lineDescriptions[1] = "en5";
    stub->m_lineDescriptions[2] = "en0";
    QList<NetworkRoute::LocalAddress> locals;
    auto la = [](const QString &i, const QString &ip, int pf) {
        NetworkRoute::LocalAddress a;
        a.iface = i;
        a.ip = QHostAddress(ip);
        a.prefix = pf;
        return a;
    };
    locals << la("lo0", "127.0.0.1", 8) << la("en5", "172.18.2.138", 24)
           << la("en0", "192.168.1.20", 24);
    NetworkRoute::setResolverForTest([locals]() { return locals; },
        [](const QHostAddress &t) {
            if (t.isInSubnet(QHostAddress("172.18.2.0"), 24) || t.isInSubnet(QHostAddress("10.50.0.0"), 16))
                return QHostAddress("172.18.2.138");
            if (t.isLoopback())
                return QHostAddress("127.0.0.1");
            return QHostAddress("192.168.1.20");      // the default route
        });
    InputOutputMap *iom = doc->inputOutputMap();
    while (iom->universesCount() < 8)
        iom->addUniverse();
    return stub;
}

struct ResolverReset
{
    ~ResolverReset() { NetworkRoute::setResolverForTest(nullptr, nullptr); }
};

void typeInto(QLineEdit *edit, const QString &text)
{
    edit->setFocus();
    edit->selectAll();
    QTest::keyClicks(edit, text);
}
}

void ConnectionsTree_Test::portAddressTakesABareNumber()
{
    quint32 pa = 0;
    QVERIFY(UniversePatcher::parsePortAddress("15", pa));
    QCOMPARE(pa, quint32(15));
    QCOMPARE(UniversePatcher::portAddressText(pa), QString("0:0:15"));
    QVERIFY(UniversePatcher::parsePortAddress(" 300 ", pa));
    QCOMPARE(UniversePatcher::portAddressText(pa), QString("1:2:12"));     // 256 + 32 + 12
    QVERIFY(UniversePatcher::parsePortAddress("32767", pa));
    QCOMPARE(UniversePatcher::portAddressText(pa), QString("127:15:15"));
    // net:subnet:universe as before.
    QVERIFY(UniversePatcher::parsePortAddress("1:2:3", pa));
    QCOMPARE(pa, quint32((1 << 8) | (2 << 4) | 3));
    QVERIFY(UniversePatcher::portAddressError("1:2:3").isEmpty());
    // Out of range or not a number: refused, saying why.
    QVERIFY(UniversePatcher::parsePortAddress("32768", pa) == false);
    QVERIFY2(UniversePatcher::portAddressError("32768").contains("32767"),
             qPrintable(UniversePatcher::portAddressError("32768")));
    QVERIFY(UniversePatcher::parsePortAddress("0:16:0", pa) == false);
    QVERIFY(UniversePatcher::parsePortAddress("abc", pa) == false);
    QVERIFY(UniversePatcher::parsePortAddress("-1", pa) == false);
    QVERIFY(UniversePatcher::portAddressError("abc").contains("0 to 32767"));
}

void ConnectionsTree_Test::interfaceFollowsTheDestination()
{
    ResolverReset reset;
    networkMachine(m_doc);
    const QStringList lines = QStringList() << "127.0.0.1" << "172.18.2.138" << "192.168.1.20";
    typedef UniversePatcher::Destination D;

    // What Send To's text means.
    QCOMPARE(int(UniversePatcher::readDestination("").kind), int(D::Broadcast));
    QCOMPARE(int(UniversePatcher::readDestination("broadcast").kind), int(D::Broadcast));
    QCOMPARE(int(UniversePatcher::readDestination("255.255.255.255").kind), int(D::Broadcast));
    QCOMPARE(int(UniversePatcher::readDestination("172.18.").kind), int(D::Partial));
    const D bad = UniversePatcher::readDestination("172.18.2.x");
    QCOMPARE(int(bad.kind), int(D::Invalid));
    QVERIFY2(bad.error.contains("not an IP address"), qPrintable(bad.error));
    QCOMPARE(int(UniversePatcher::readDestination("300.1.1.1").kind), int(D::Invalid));
    const D node = UniversePatcher::readDestination(" 172.18.2.60 ");
    QCOMPARE(int(node.kind), int(D::Unicast));
    QCOMPARE(node.address, QString("172.18.2.60"));
    // A local network's broadcast address is broadcast, on that network.
    const D directed = UniversePatcher::readDestination("172.18.2.255");
    QCOMPARE(int(directed.kind), int(D::Broadcast));
    QCOMPARE(directed.network, QString("172.18.2.0/24"));

    // On a network of its own: that interface.
    UniversePatcher::AutoLine a = UniversePatcher::autoLine(lines, node, -1);
    QCOMPARE(a.line, 1);
    QCOMPARE(a.via, QString("en5 · 172.18.2.138"));
    QVERIFY2(a.why.contains("on its network"), qPrintable(a.why));
    QVERIFY(a.fallback == false);
    a = UniversePatcher::autoLine(lines, UniversePatcher::readDestination("192.168.1.9"), 1);
    QCOMPARE(a.line, 2);
    // Routed (not the default route): where the system sends it.
    a = UniversePatcher::autoLine(lines, UniversePatcher::readDestination("10.50.0.9"), 2);
    QCOMPARE(a.line, 1);
    QVERIFY2(a.why.contains("routes"), qPrintable(a.why));
    // Only the default route reaches it: kept where it was, and said.
    a = UniversePatcher::autoLine(lines, UniversePatcher::readDestination("8.8.8.8"), 2);
    QCOMPARE(a.line, 2);
    QVERIFY(a.fallback);
    a = UniversePatcher::autoLine(lines, UniversePatcher::readDestination("8.8.8.8"), -1);
    QCOMPARE(a.line, 1);                        // the first that is not loopback
    // Broadcast: on the network typed, else where it was.
    QCOMPARE(UniversePatcher::autoLine(lines, directed, 2).line, 1);
    QCOMPARE(UniversePatcher::autoLine(lines, UniversePatcher::readDestination("192.168.1.255"), 1).line, 2);
    QCOMPARE(UniversePatcher::autoLine(lines, D(), 2).line, 2);
    QCOMPARE(UniversePatcher::autoLine(lines, D(), -1).line, 1);
}

void ConnectionsTree_Test::typingAnIpPicksSendToAndTheInterface()
{
    ResolverReset reset;
    networkMachine(m_doc);
    InputOutputMap *iom = m_doc->inputOutputMap();

    ConnectionEditor ed(m_doc, 3);
    ed.show();
    pickProtocol(ed, "ArtNet");
    // The interface is shown, not asked.
    QVERIFY(ed.m_interfaceAuto->isVisibleTo(&ed));
    QVERIFY(ed.m_interfaceCombo->isVisibleTo(&ed) == false);
    QCOMPARE(ed.m_interfaceChoose->text(), QString("Choose"));
    QCOMPARE(ed.m_interfaceCombo->currentIndex(), 1);       // not loopback
    QVERIFY(ed.m_targetIP->text().isEmpty());              // empty is broadcast

    // Typing an IP: Send To is that node -- no list to scroll -- and the
    // interface the one on its network.
    typeInto(ed.m_targetIP, "192.168.1.9");
    QCOMPARE(ed.m_interfaceCombo->currentIndex(), 2);
    QVERIFY2(ed.m_interfaceAuto->text().contains("en0 · 192.168.1.20"), qPrintable(ed.m_interfaceAuto->text()));
    QVERIFY2(ed.m_targetNote->text().contains("Unicast to 192.168.1.9"), qPrintable(ed.m_targetNote->text()));
    QVERIFY(ed.m_targetPort->isEnabled());
    // A bare number is the universe on the node.
    typeInto(ed.m_targetPort, "300");
    emit ed.m_targetPort->editingFinished();
    QCOMPARE(ed.m_targetPort->text(), QString("1:2:12"));
    QVERIFY2(ed.apply(), qPrintable(ed.error()));
    OutputPatch *op = iom->universe(3)->outputPatch(0);
    QCOMPARE(op->output(), quint32(2));
    QCOMPARE(op->getPluginParameters().value("outputIP").toString(), QString("192.168.1.9"));
    QCOMPARE(op->getPluginParameters().value("outputUni").toUInt(), quint32(300));

    // Opened again: automatic still, as the route agrees.
    ConnectionEditor b(m_doc, 3);
    b.show();
    QVERIFY(b.m_autoInterface);
    QCOMPARE(b.m_targetIP->text(), QString("192.168.1.9"));
    // A network's broadcast address: broadcast, on that network.
    typeInto(b.m_targetIP, "172.18.2.255");
    QCOMPARE(b.m_interfaceCombo->currentIndex(), 1);
    QVERIFY2(b.m_targetNote->text().contains("Broadcast on 172.18.2.0/24"), qPrintable(b.m_targetNote->text()));
    QVERIFY(b.m_targetPort->isEnabled() == false);
    QVERIFY2(b.apply(), qPrintable(b.error()));
    op = iom->universe(3)->outputPatch(0);
    QCOMPARE(op->output(), quint32(1));
    QVERIFY(op->getPluginParameters().contains("outputIP") == false);

    // Not an address: says why, changes nothing.
    ConnectionEditor c(m_doc, 3);
    c.show();
    typeInto(c.m_targetIP, "172.18.2.x");
    QVERIFY2(c.m_targetNote->text().contains("not an IP address"), qPrintable(c.m_targetNote->text()));
    QVERIFY(c.apply() == false);
    QVERIFY2(c.error().contains("not an IP address"), qPrintable(c.error()));
    // A universe past the last: refused, saying the highest.
    typeInto(c.m_targetIP, "172.18.2.60");
    c.m_targetPort->setText("40000");
    QVERIFY(c.apply() == false);
    QVERIFY2(c.error().contains("32767"), qPrintable(c.error()));
    QCOMPARE(iom->universe(3)->outputPatch(0)->output(), quint32(1));
    QVERIFY(iom->universe(3)->outputPatch(0)->getPluginParameters().contains("outputIP") == false);

    // Picking a node heard on the network fills both and picks its interface.
    QLCIOPlugin::Device node = makeDevice(1, "Stage Left Node", "172.18.2.50");
    node.portLabels << "0:0:15";
    node.portUniverses << 15;
    static_cast<IOPluginStub *>(m_doc->ioPluginCache()->plugins().at(0))->m_devices << node;
    ConnectionEditor d(m_doc, 4);
    d.show();
    pickProtocol(d, "ArtNet");
    QCOMPARE(d.m_targetCombo->count(), 2);          // Broadcast, the node's port
    d.m_targetCombo->setCurrentIndex(1);
    QCOMPARE(d.m_targetIP->text(), QString("172.18.2.50"));
    QCOMPARE(d.m_targetPort->text(), QString("0:0:15"));
    QCOMPARE(d.m_interfaceCombo->currentIndex(), 1);
}

void ConnectionsTree_Test::aHandPickedInterfaceStaysChosen()
{
    ResolverReset reset;
    networkMachine(m_doc);
    InputOutputMap *iom = m_doc->inputOutputMap();
    // A saved show sending to the show network out of the house interface:
    // chosen by hand, and kept so.
    QVERIFY(iom->setOutputPatch(5, "ArtNet", "", 2, false, 0));
    iom->universe(5)->outputPatch(0)->setPluginParameter("outputIP", "172.18.2.50");
    iom->universe(5)->outputPatch(0)->setPluginParameter("outputUni", 15);
    // And one broadcasting on the house network: its interface stays too.
    QVERIFY(iom->setOutputPatch(6, "ArtNet", "", 2, false, 0));

    ConnectionEditor ed(m_doc, 5);
    ed.show();
    QVERIFY(ed.m_autoInterface == false);
    QVERIFY(ed.m_interfaceCombo->isVisibleTo(&ed));
    QCOMPARE(ed.m_interfaceCombo->currentIndex(), 2);
    QCOMPARE(ed.m_interfaceChoose->text(), QString("Automatic"));
    QVERIFY(ed.apply());
    QCOMPARE(iom->universe(5)->outputPatch(0)->output(), quint32(2));
    QCOMPARE(iom->universe(5)->outputPatch(0)->getPluginParameters().value("outputIP").toString(),
             QString("172.18.2.50"));

    // Automatic again: the network the node is on.
    ed.m_interfaceChoose->click();
    QVERIFY(ed.m_autoInterface);
    QCOMPARE(ed.m_interfaceCombo->currentIndex(), 1);
    QVERIFY(ed.apply());
    QCOMPARE(iom->universe(5)->outputPatch(0)->output(), quint32(1));

    ConnectionEditor bc(m_doc, 6);
    QVERIFY(bc.m_autoInterface);
    QCOMPARE(bc.m_interfaceCombo->currentIndex(), 2);
    QVERIFY(bc.apply());
    QCOMPARE(iom->universe(6)->outputPatch(0)->output(), quint32(2));
}

void ConnectionsTree_Test::byUniverseShowsTheSelectedUniversesSettings()
{
    ResolverReset reset;
    networkMachine(m_doc);
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setOutputPatch(1, "ArtNet", "", 1, false, 0));
    iom->universe(1)->outputPatch(0)->setPluginParameter("outputIP", "172.18.2.50");
    iom->universe(1)->outputPatch(0)->setPluginParameter("outputUni", 15);

    ConnectionsTree tree(m_doc);
    showUniverseList(tree);
    tree.m_refreshTimer->stop();
    // The list, then the settings, then the DMX grid.
    QCOMPARE(tree.m_universeSplit->widget(0), static_cast<QWidget *>(tree.m_paneStack));
    QVERIFY(tree.m_universeSplit->widget(1)->isAncestorOf(tree.m_output));
    QCOMPARE(tree.m_paneStack->currentWidget(), static_cast<QWidget *>(tree.m_panePlaceholder));

    clickUniverse(tree, 1);
    QCOMPARE(tree.m_paneStack->currentWidget(), static_cast<QWidget *>(tree.m_connPane));
    QCOMPARE(tree.m_connPane->universe(), quint32(1));
    QVERIFY2(tree.m_connPane->m_paneTitle->text().startsWith("Universe 2"), qPrintable(tree.m_connPane->m_paneTitle->text()));
    QCOMPARE(tree.m_connPane->m_targetIP->text(), QString("172.18.2.50"));
    QCOMPARE(tree.m_connPane->m_targetPort->text(), QString("0:0:15"));
    QVERIFY(tree.m_connPane->m_buttons->isVisibleTo(tree.m_connPane) == false);
    QCOMPARE(tree.m_output->universe(), quint32(1));

    // Changed in the pane: made as it is committed, and the row follows.
    typeInto(tree.m_connPane->m_targetPort, "17");
    emit tree.m_connPane->m_targetPort->editingFinished();
    QApplication::processEvents();
    QCOMPARE(iom->universe(1)->outputPatch(0)->getPluginParameters().value("outputUni").toUInt(),
             quint32(17));
    QCOMPARE(universeRow(tree.m_tree, 1)->text(COL_U), QString("0:1:1"));
    QCOMPARE(tree.m_connPane->m_targetPort->text(), QString("0:1:1"));
    // Refused in the pane: it says why there; nothing changes.
    typeInto(tree.m_connPane->m_targetPort, "40000");
    emit tree.m_connPane->m_targetPort->editingFinished();
    QApplication::processEvents();
    QVERIFY(tree.m_connPane->m_paneNote->isVisibleTo(tree.m_connPane));
    QVERIFY(tree.m_connPane->m_paneNote->text().contains("32767"));
    QCOMPARE(iom->universe(1)->outputPatch(0)->getPluginParameters().value("outputUni").toUInt(),
             quint32(17));
    // Esc puts it back.
    tree.m_connPane->reject();
    QCOMPARE(tree.m_connPane->m_targetPort->text(), QString("0:1:1"));
    QVERIFY(tree.m_connPane->isVisibleTo(&tree));

    // Another universe: the pane follows the selection.
    clickUniverse(tree, 4);
    QCOMPARE(tree.m_connPane->universe(), quint32(4));
    QCOMPARE(tree.m_connPane->m_protocolCombo->currentData().toString(), QString());

    // At every size: the list, the settings (whole width, in the window,
    // filled for the selected universe), then the DMX grid, which is what
    // gives way -- fewer channels to a row.
    clickUniverse(tree, 1);
    foreach (const QSize &size, QList<QSize>() << QSize(1024, 640) << QSize(1280, 800)
                                               << QSize(1920, 1080))
    {
        tree.resize(size);
        QApplication::processEvents();
        QApplication::processEvents();
        const QString at = QString("%1x%2").arg(size.width()).arg(size.height());
        auto rectOf = [&tree](QWidget *w) { return QRect(w->mapTo(&tree, QPoint(0, 0)), w->size()); };
        const QRect list = rectOf(tree.m_tree);
        const QRect pane = rectOf(tree.m_connPane);
        const QRect grid = rectOf(tree.m_outScroll);
        QVERIFY2(tree.m_connPane->isVisible(), qPrintable(at));
        QVERIFY2(tree.rect().contains(pane), qPrintable(at));
        QVERIFY2(pane.width() >= 330 && pane.height() >= 400,
                 qPrintable(QString("%1: pane %2x%3").arg(at).arg(pane.width()).arg(pane.height())));
        QVERIFY2(list.width() >= size.width() / 4,
                 qPrintable(QString("%1: list %2, pane %3, grid %4").arg(at).arg(list.width())
                            .arg(pane.width()).arg(grid.width())));
        QVERIFY2(list.right() < pane.left(), qPrintable(at));
        // At 1024 the list keeps the output side whole and the grid gives
        // way first (its handle brings it back); wider, it is there.
        if (size.width() >= 1280)
        {
            QVERIFY2(pane.right() < grid.left(), qPrintable(at));
            QVERIFY2(tree.m_outScroll->isVisible() && grid.width() > 100, qPrintable(at));
            QVERIFY2(tree.rect().contains(grid), qPrintable(at));
            QVERIFY2(tree.m_output->columns() >= 4, qPrintable(at));
            // The whole grid row is in view: no column cut off at the side.
            QVERIFY2(tree.m_output->width() <= tree.m_outScroll->viewport()->width(),
                     qPrintable(QString("%1: grid %2 in %3").arg(at).arg(tree.m_output->width())
                                .arg(tree.m_outScroll->viewport()->width())));
        }
        // Its fields are there, for the universe picked.
        QCOMPARE(tree.m_connPane->universe(), quint32(1));
        QVERIFY2(tree.m_connPane->m_protocolCombo->isVisible(), qPrintable(at));
        QVERIFY2(tree.m_connPane->m_targetCombo->isVisible(), qPrintable(at));
        QVERIFY2(tree.m_connPane->m_targetPort->isVisible(), qPrintable(at));
        const QRect sendTo = rectOf(tree.m_connPane->m_targetCombo);
        QVERIFY2(pane.contains(sendTo), qPrintable(at));
    }
    QCOMPARE(tree.m_output->columns(), 16);              // 1920: all of them
}

namespace
{
/* A By universe cell edited the way a hand does it: a double-click on the
   cell, then the value typed and Enter (a field) or picked (a list). A
   refusal's message is answered and its text kept in @p said. True when an
   editor opened. */
bool editCellByHand(ConnectionsTree &tree, quint32 universe, int column, const QString &value,
                    QString *said = nullptr)
{
    QTreeWidgetItem *row = universeRow(tree.m_tree, universe);
    if (row == NULL)
        return false;
    const QModelIndex idx = tree.m_tree->indexFromItem(row, column);
    tree.m_tree->scrollTo(idx);
    QApplication::processEvents();
    QWidget *vp = tree.m_tree->viewport();
    /* The list never scrolls sideways by itself (rows are what is picked):
       bring the column into view as a hand on the scroll bar would. */
    QScrollBar *h = tree.m_tree->horizontalScrollBar();
    QRect cell = tree.m_tree->visualRect(idx);
    if (cell.left() < 0 || cell.right() > vp->width())
    {
        h->setValue(h->value() + cell.left() - 20);
        QApplication::processEvents();
        cell = tree.m_tree->visualRect(idx);
    }
    if (vp->rect().contains(cell.center()) == false)
    {
        qWarning() << "cell" << column << "of universe" << universe << "is not in view" << cell << vp->size();
        return false;
    }
    const QPoint at = cell.center();
    const QPointF global = vp->mapToGlobal(QPointF(at));
    auto send = [vp, at, global](QEvent::Type type, Qt::MouseButtons held) {
        QMouseEvent ev(type, QPointF(at), global, Qt::LeftButton, held, Qt::NoModifier);
        QApplication::sendEvent(vp, &ev);
    };
    send(QEvent::MouseButtonPress, Qt::LeftButton);
    send(QEvent::MouseButtonRelease, Qt::NoButton);
    send(QEvent::MouseButtonPress, Qt::LeftButton);
    send(QEvent::MouseButtonDblClick, Qt::LeftButton);
    send(QEvent::MouseButtonRelease, Qt::NoButton);
    QApplication::processEvents();
    QApplication::processEvents();

    QWidget *editor = nullptr;
    foreach (QWidget *w, vp->findChildren<QWidget *>())
        if (w->isVisible() && (qobject_cast<QLineEdit *>(w) || qobject_cast<QComboBox *>(w))
                && qobject_cast<QComboBox *>(w->parentWidget()) == nullptr)
            editor = w;
    if (editor == nullptr)
    {
        qWarning() << "no editor on universe" << universe << "column" << column << "at" << at
                   << "item there" << (tree.m_tree->itemAt(at) != NULL ? tree.m_tree->itemAt(at)->text(0) : QString())
                   << "column there" << tree.m_tree->columnAt(at.x())
                   << "grid cell" << tree.isGridCell(idx);
        return false;
    }

    QString message;
    QTimer answer;
    answer.setInterval(10);
    QObject::connect(&answer, &QTimer::timeout, [&message]() {
        if (QMessageBox *box = qobject_cast<QMessageBox *>(modalOrFixtureEditor()))
        {
            message = box->text();
            box->accept();
        }
    });
    answer.start();
    if (QLineEdit *edit = qobject_cast<QLineEdit *>(editor))
    {
        edit->selectAll();
        QTest::keyClicks(edit, value);
        QTest::keyClick(edit, Qt::Key_Return);
    }
    else if (QComboBox *combo = qobject_cast<QComboBox *>(editor))
    {
        int i = combo->findData(value);
        if (i < 0)
            i = combo->findText(value);
        if (i < 0)
            return false;
        combo->setCurrentIndex(i);
        emit combo->activated(i);
    }
    for (int k = 0; k < 5; k++)
        QApplication::processEvents();
    if (said != nullptr)
        *said = message;
    return true;
}
}

void ConnectionsTree_Test::byUniverseCellsEditThePatch()
{
    ResolverReset reset;
    // Mode, turned on (Columns): off by default. P, Target and U always.
    QSettings().setValue(QStringLiteral("connections/universeColumns2"),
                         QStringList() << "output" << "u" << "mode" << "input" << "pt");
    networkMachine(m_doc);
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setOutputPatch(1, "ArtNet", "", 1, false, 0));
    iom->universe(1)->outputPatch(0)->setPluginParameter("outputIP", "172.18.2.50");
    iom->universe(1)->outputPatch(0)->setPluginParameter("outputUni", 15);

    ConnectionsTree tree(m_doc);
    showUniverseList(tree);
    tree.m_refreshTimer->stop();
    clickUniverse(tree, 1);

    // Which cells are fields: a patched universe's patch columns.
    QTreeWidgetItem *row = universeRow(tree.m_tree, 1);
    QVERIFY(tree.isGridCell(tree.m_tree->indexFromItem(row, COL_IP)));
    QVERIFY(tree.isGridCell(tree.m_tree->indexFromItem(row, COL_DETAIL)) == false);
    QTreeWidgetItem *unpatched = universeRow(tree.m_tree, 4);
    QVERIFY(tree.isGridCell(tree.m_tree->indexFromItem(unpatched, COL_OUTPUT)));
    QVERIFY(tree.isGridCell(tree.m_tree->indexFromItem(unpatched, COL_IP)) == false);
    // The editor a cell opens holds what it says.
    QWidget *holder = new QWidget(&tree);
    QLineEdit *ipEdit = qobject_cast<QLineEdit *>(
        tree.createCellEditor(holder, tree.m_tree->indexFromItem(row, COL_IP)));
    QVERIFY(ipEdit != NULL);
    QCOMPARE(ipEdit->text(), QString("172.18.2.50"));
    // Target holds the IP it shows, P the protocol it shows (bench M10:
    // a protocol list over the whole destination did not look right).
    QLineEdit *targetEdit = qobject_cast<QLineEdit *>(
        tree.createCellEditor(holder, tree.m_tree->indexFromItem(row, COL_OUTPUT)));
    QVERIFY(targetEdit != NULL);
    QCOMPARE(targetEdit->text(), QString("172.18.2.50"));
    QCOMPARE(row->text(COL_OUTPUT), targetEdit->text());
    QComboBox *protoCombo = qobject_cast<QComboBox *>(
        tree.createCellEditor(holder, tree.m_tree->indexFromItem(row, COL_PROTO)));
    QVERIFY(protoCombo != NULL);
    QCOMPARE(protoCombo->currentData().toString(), QString("ArtNet"));
    QVERIFY2(protoCombo->currentText().startsWith(row->text(COL_PROTO) + " "),
             qPrintable(protoCombo->currentText()));
    delete holder;

    // A bare number in U is the universe on the node: double-click the
    // cell, type, Enter -- as a hand does.
    QVERIFY(editCellByHand(tree, 1, COL_U, "16"));
    OutputPatch *op = iom->universe(1)->outputPatch(0);
    QCOMPARE(op->getPluginParameters().value("outputUni").toUInt(), quint32(16));
    QCOMPARE(universeRow(tree.m_tree, 1)->text(COL_U), QString("0:1:0"));
    // The pane beside it shows it too.
    QCOMPARE(tree.m_connPane->m_targetPort->text(), QString("0:1:0"));
    // An IP, typed in Target: sent there, out of the interface on its network.
    QVERIFY(editCellByHand(tree, 1, COL_OUTPUT, "192.168.1.9"));
    op = iom->universe(1)->outputPatch(0);
    QCOMPARE(op->output(), quint32(2));
    QCOMPARE(op->getPluginParameters().value("outputIP").toString(), QString("192.168.1.9"));
    QCOMPARE(tree.m_connPane->m_targetIP->text(), QString("192.168.1.9"));
    QCOMPARE(tree.m_connPane->m_protocolCombo->currentData().toString(), QString("ArtNet"));
    QCOMPARE(universeRow(tree.m_tree, 1)->text(COL_OUTPUT), QString("192.168.1.9"));
    // Mode and passthrough: lists.
    QVERIFY(editCellByHand(tree, 1, COL_MODE, "Full"));
    QCOMPARE(iom->universe(1)->outputPatch(0)->getPluginParameters().value("transmitMode").toString(),
             QString("Full"));
    QVERIFY(editCellByHand(tree, 1, COL_PT, "on"));
    QVERIFY(iom->getUniversePassthrough(1));
    // Refused: says why, changes nothing.
    QString said;
    QVERIFY(editCellByHand(tree, 1, COL_U, "40000", &said));
    QVERIFY2(said.contains("32767"), qPrintable(said));
    QString error;
    QCOMPARE(iom->universe(1)->outputPatch(0)->getPluginParameters().value("outputUni").toUInt(),
             quint32(16));
    QVERIFY(tree.commitCell(1, COL_IP, "nope", &error) == false);
    QVERIFY2(error.contains("not an IP address"), qPrintable(error));

    // An unpatched universe given Art-Net from its Target cell: nothing is
    // sent yet -- the pane takes the pick, and Broadcast picked there
    // patches it, on the first interface that is not loopback.
    QVERIFY(editCellByHand(tree, 4, COL_OUTPUT, "ArtNet"));
    QCOMPARE(iom->universe(4)->outputPatchesCount(), 0);
    QCOMPARE(tree.m_connPane->universe(), quint32(4));
    QCOMPARE(tree.m_connPane->m_protocolCombo->currentData().toString(), QString("ArtNet"));
    tree.m_connPane->m_targetCombo->setCurrentIndex(0);
    QApplication::processEvents();
    QCOMPARE(iom->universe(4)->outputPatchesCount(), 1);
    QCOMPARE(iom->universe(4)->outputPatch(0)->output(), quint32(1));
    // And taken off it again, from P.
    QVERIFY(editCellByHand(tree, 4, COL_PROTO, ""));
    // A double-click on the name renames it in place: no window.
    {
        EditorSpy spy;
        QVERIFY(doubleClickRow(tree, universeRow(tree.m_tree, 1)));
        QCOMPARE(spy.opened, 0);
        QLineEdit *name = nullptr;
        QTRY_VERIFY((name = tree.m_tree->viewport()->findChild<QLineEdit *>()) != nullptr
                    && name->isVisible());
        QTest::keyClick(name, Qt::Key_Escape);
    }
    QCOMPARE(iom->universe(4)->outputPatchesCount(), 0);
}


/****************************************************************************
 * Feedback patched like input and output
 ****************************************************************************/

/** The texts of the context menu on @p item (the menu is closed again). */
static QStringList menuTextsOn(ConnectionsTree &tree, QTreeWidgetItem *item)
{
    QStringList seen;
    QTimer::singleShot(0, [&seen]() {
        QMenu *m = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        if (m == NULL)
            return;
        foreach (QAction *a, m->actions())
        {
            seen << a->text();
            if (a->menu() != NULL)
            {
                foreach (QAction *sub, a->menu()->actions())
                    seen << QStringLiteral("  > ") + sub->text();
            }
        }
        m->close();
    });
    tree.slotContextMenu(tree.m_tree->visualItemRect(item).center());
    QApplication::processEvents();
    return seen;
}

void ConnectionsTree_Test::feedbackMenuItemOnlyOnAFeedbackLine()
{
    IOPluginStub *stub = stubOf(m_doc);
    stub->m_linesAreHardware = true;
    stub->m_lineNames = QStringList() << "Pad";
    const QString item = QStringLiteral("Patch a Universe Here (feedback)");

    for (int pass = 0; pass < 2; pass++)
    {
        stub->m_hasFeedback = (pass == 1);
        ConnectionsTree tree(m_doc);
        tree.show();
        tree.m_tree->expandAll();
        QList<QTreeWidgetItem *> lines = itemsOfKind(tree.m_tree, KIND_LINE);
        QVERIFY(lines.isEmpty() == false);
        tree.m_tree->scrollToItem(lines.first());
        const QStringList seen = menuTextsOn(tree, lines.first());
        QVERIFY2(seen.isEmpty() == false, "no menu opened");
        bool has = false;
        foreach (const QString &t, seen)
            has = has || t.startsWith(item);
        QCOMPARE(has, pass == 1);
        // The other two patches are there both times.
        QVERIFY2(seen.join("|").contains("Patch a Universe Here (input)"), qPrintable(seen.join("|")));
    }
}

void ConnectionsTree_Test::feedbackIsPatchedFromAUniverseAndUndone()
{
    IOPluginStub *stub = stubOf(m_doc);
    stub->m_linesAreHardware = true;
    stub->m_hasFeedback = true;
    stub->m_lineNames = QStringList() << "Pad" << "Other";
    InputOutputMap *iom = m_doc->inputOutputMap();
    while (iom->universesCount() < 2)
        iom->addUniverse();
    QVERIFY(iom->setInputPatch(0, stub->name(), QString(), 0));

    ConnectionsTree tree(m_doc);
    tree.m_byUniverse->setChecked(true);
    tree.show();
    tree.refresh();
    QTreeWidgetItem *row = universeRow(tree.m_tree, 0);
    QVERIFY(row != NULL);
    QStringList seen = menuTextsOn(tree, row);
    QVERIFY2(seen.join("|").contains("Send Feedback To"), qPrintable(seen.join("|")));
    QVERIFY(seen.join("|").contains("Pad") && seen.join("|").contains("Other"));
    QVERIFY2(seen.join("|").contains("Remove Feedback") == false, qPrintable(seen.join("|")));
    // A universe with no input has nowhere to send it from.
    {
        QMenu bare;
        const ConnectionsTree::FeedbackMenu none = tree.addFeedbackActions(bare, 1);
        QVERIFY(none.send == NULL && none.remove == NULL);
        QVERIFY(bare.actions().isEmpty());
    }

    tree.setFeedback(0, stub->name(), 1);
    QVERIFY(iom->feedbackPatch(0) != NULL);
    QCOMPARE(iom->feedbackPatch(0)->output(), quint32(1));
    QCOMPARE(tree.m_note->text(), QString("Feedback goes back to Other"));
    seen = menuTextsOn(tree, universeRow(tree.m_tree, 0));
    QVERIFY(seen.join("|").contains("Remove Feedback"));
    QVERIFY2(seen.join("|").contains("Send Feedback To") == false, qPrintable(seen.join("|")));

    const QString shotDir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (shotDir.isEmpty() == false)
    {
        QDir().mkpath(shotDir);
        const QList<QSize> sizes { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) };
        foreach (const QSize &z, sizes)
        {
            tree.resize(z);
            QApplication::processEvents();
            tree.grab().save(QStringLiteral("%1/feedback-connections-%2x%3.png")
                                 .arg(shotDir).arg(z.width()).arg(z.height()));
        }
    }

    // Undo puts the universe back as it was.
    QVERIFY(iom->patchUndo()->canUndo());
    iom->patchUndo()->undo();
    QVERIFY(iom->feedbackPatch(0) == NULL);

    tree.setFeedback(0, stub->name(), 0);
    QVERIFY(iom->feedbackPatch(0) != NULL);
    tree.setFeedback(0, QString(), 0);
    QVERIFY(iom->feedbackPatch(0) == NULL);
    iom->patchUndo()->undo();
    QVERIFY(iom->feedbackPatch(0) != NULL);
}

void ConnectionsTree_Test::inputPairsItsOwnOutputAsFeedback()
{
    IOPluginStub *stub = stubOf(m_doc);
    stub->m_linesAreHardware = true;
    stub->m_hasFeedback = true;
    stub->m_lineNames = QStringList() << "Pad" << "Other";
    InputOutputMap *iom = m_doc->inputOutputMap();
    while (iom->universesCount() < 3)
        iom->addUniverse();
    ConnectionsTree tree(m_doc);

    QVERIFY(iom->setInputPatch(0, stub->name(), QString(), 1));
    QCOMPARE(tree.autoPairFeedback(0), QString("Other"));
    QVERIFY(iom->feedbackPatch(0) != NULL);
    QCOMPARE(iom->feedbackPatch(0)->output(), quint32(1));
    QCOMPARE(tree.m_note->text(), QString("Feedback goes back to Other"));
    // Already has one: left alone.
    QVERIFY(iom->setInputPatch(0, stub->name(), QString(), 0));
    QCOMPARE(tree.autoPairFeedback(0), QString());
    QCOMPARE(iom->feedbackPatch(0)->output(), quint32(1));

    // Two outputs of the same name: no unique match, no guess.
    stub->m_lineNames = QStringList() << "Twin" << "Twin";
    QVERIFY(iom->setInputPatch(1, stub->name(), QString(), 0));
    QCOMPARE(iom->pairFeedback(1), QString());
    QVERIFY(iom->feedbackPatch(1) == NULL);

    // A network protocol needs an address: never paired by name.
    stub->m_lineNames = QStringList() << "Pad";
    stub->m_linesAreHardware = false;
    stub->m_supportsTargets = true;
    QVERIFY(iom->setInputPatch(2, stub->name(), QString(), 0));
    QCOMPARE(iom->pairFeedback(2), QString());
    QVERIFY(iom->feedbackPatch(2) == NULL);
}

void ConnectionsTree_Test::thePaneSetsTheSlotLikeTheToolbar()
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    while (iom->universesCount() < 2)
        iom->addUniverse();
    InputOutputManager mgr(nullptr, m_doc);
    mgr.show();
    mgr.m_devicesTree->m_byUniverse->setChecked(true);
    mgr.m_devicesTree->refresh();
    ConnectionEditor *pane = mgr.m_devicesTree->m_connPane;
    QVERIFY(pane != nullptr && pane->m_slotCombo != nullptr);
    // Beside Name, in the pane.
    QVERIFY(pane->m_topForm->labelForField(pane->m_slotCombo) != nullptr);
    QLabel *slotLabel = qobject_cast<QLabel *>(pane->m_topForm->labelForField(pane->m_slotCombo));
    QVERIFY(slotLabel != nullptr);
    QCOMPARE(slotLabel->text(), QString("Slot:"));

    pane->setUniverse(1, QString(), 0);
    QCOMPARE(pane->universe(), quint32(1));
    QCOMPARE(iom->universeSlotOwner(1), RigOwner::Tour);
    QCOMPARE(pane->m_slotCombo->currentData().toInt(), int(RigOwner::Tour));

    pane->m_slotCombo->setCurrentIndex(pane->m_slotCombo->findData(int(RigOwner::House)));
    QTRY_COMPARE(iom->universeSlotOwner(1), RigOwner::House);
    QVERIFY(m_doc->isModified());

    // The Universes toolbar shows it for that universe.
    mgr.m_ioTabs->setCurrentIndex(1);
    mgr.selectUniverse(1);
    QCOMPARE(mgr.m_uniSlotCombo->currentData().toInt(), int(RigOwner::House));
    // And back: set there, shown in the pane.
    mgr.m_uniSlotCombo->setCurrentIndex(mgr.m_uniSlotCombo->findData(int(RigOwner::Tour)));
    QCOMPARE(iom->universeSlotOwner(1), RigOwner::Tour);
    mgr.m_ioTabs->setCurrentIndex(0);
    pane->reloadIfClean();
    QCOMPARE(pane->m_slotCombo->currentData().toInt(), int(RigOwner::Tour));

    // Undoable like the other edits in the pane.
    pane->m_slotCombo->setCurrentIndex(pane->m_slotCombo->findData(int(RigOwner::House)));
    QTRY_COMPARE(iom->universeSlotOwner(1), RigOwner::House);
    QVERIFY(iom->patchUndo()->canUndo());
    iom->patchUndo()->undo();
    QCOMPARE(iom->universeSlotOwner(1), RigOwner::Tour);
    mgr.m_devicesTree->refresh();           // as the tree's Undo button does: the pane reads it again
    QCOMPARE(pane->m_slotCombo->currentData().toInt(), int(RigOwner::Tour));

    // Saved and loaded again.
    pane->m_slotCombo->setCurrentIndex(pane->m_slotCombo->findData(int(RigOwner::House)));
    QTRY_COMPARE(iom->universeSlotOwner(1), RigOwner::House);
    QByteArray xml;
    {
        QBuffer buf(&xml);
        buf.open(QIODevice::WriteOnly);
        QXmlStreamWriter w(&buf);
        w.writeStartDocument();
        QVERIFY(iom->saveXML(&w));
        w.writeEndDocument();
    }
    Doc other(this);
    // No plugins loaded here: the stub is one instance, the first Doc owns it.
    QXmlStreamReader r(xml);
    while (r.readNextStartElement() == false && r.atEnd() == false) {}
    QVERIFY(other.inputOutputMap()->loadXML(r));
    QCOMPARE(other.inputOutputMap()->universeSlotOwner(1), RigOwner::House);
    QCOMPARE(other.inputOutputMap()->universeSlotOwner(0), RigOwner::Tour);
}

/** The objectNames of the actions on the context menu of @p item (closed again). */
static QStringList menuActionNamesOn(ConnectionsTree &tree, QTreeWidgetItem *item)
{
    QStringList names;
    QTimer::singleShot(0, [&names]() {
        QMenu *m = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        if (m == NULL)
            return;
        foreach (QAction *a, m->actions())
            names << a->objectName();
        m->close();
    });
    tree.slotContextMenu(tree.m_tree->visualItemRect(item).center());
    QApplication::processEvents();
    return names;
}

void ConnectionsTree_Test::theUniversesTabHasADevicesCounterpart()
{
    IOPluginStub *stub = stubOf(m_doc);
    stub->m_linesAreHardware = true;
    stub->m_lineNames = QStringList() << "Pad";
    InputOutputMap *iom = m_doc->inputOutputMap();
    while (iom->universesCount() < 2)
        iom->addUniverse();
    QVERIFY(iom->setInputPatch(0, stub->name(), QString(), 0));

    InputOutputManager mgr(nullptr, m_doc);
    mgr.show();
    ConnectionsTree *tree = mgr.m_devicesTree;
    tree->m_byUniverse->setChecked(true);
    tree->refresh();
    QTreeWidgetItem *row = universeRow(tree->m_tree, 0);
    QVERIFY(row != NULL);
    tree->m_tree->setCurrentItem(row);
    QTRY_VERIFY(tree->m_connPane->universe() == 0);
    const QStringList menu = menuActionNamesOn(*tree, row);

    /* What the Universes tab offers, each by objectName, and where the same
       thing is in Devices. A new one with no entry here fails: add it to
       Devices and to this table. */
    const QMap<QString, QString> counterpart = {
        { "uniAddUniverse", "connAddUniverse" },        // the row menu
        { "uniDeleteUniverse", "connDeleteUniverse" },  // the row menu
        { "uniUndoPatch", "connUndo" },                 // the tree's button
        { "uniName", "connName" },                      // the universe pane
        { "uniPassthrough", "connPassthrough" },
        { "uniSlotOwner", "connSlot" },
        { "uniRescan", "connRescan" },                  // the tree's button
    };
    QStringList offered;
    foreach (QAction *a, mgr.findChildren<QAction *>())
        if (a->objectName().startsWith("uni"))
            offered << a->objectName();
    foreach (QWidget *w, mgr.findChildren<QWidget *>())
        if (w->objectName().startsWith("uni") && w->objectName() != "universe"
            && w->objectName().startsWith("universe") == false)
            offered << w->objectName();
    QVERIFY2(offered.count() >= counterpart.count(), qPrintable(offered.join(", ")));
    foreach (const QString &name, offered)
    {
        QVERIFY2(counterpart.contains(name),
                 qPrintable(QString("the Universes tab offers %1 with no Devices counterpart listed").arg(name)));
        const QString there = counterpart.value(name);
        const bool inMenu = menu.contains(there);
        const bool inTree = tree->findChild<QWidget *>(there) != nullptr;
        const bool inPane = tree->m_connPane->findChild<QWidget *>(there) != nullptr;
        QVERIFY2(inMenu || inTree || inPane,
                 qPrintable(QString("%1 is not in Devices as %2").arg(name, there)));
    }

    /* The universe's own editor (the Universes tab's right side): its profile
       Edit, New and Delete, and its Audio page. Each is in the pane too. */
    mgr.m_ioTabs->setCurrentIndex(1);
    mgr.selectUniverse(0);
    QVERIFY(mgr.m_editor != nullptr);
    const QMap<QString, QStringList> editorCounterpart = {
        { "profileEdit", { "connProfileEdit" } },
        { "profileNew", { "connProfileNew" } },
        { "profileDelete", { "connProfileDelete" } },
        { "m_audioMapTree", { "connAudioInput", "connAudioOutput" } },
        { "m_srateCombo", { "connAudioRate" } },
        { "m_chansCombo", { "connAudioChannels" } },
        { "m_audioPreviewButton", { "connAudioPreview" } },
        { "m_levelProgress", { "connAudioLevel" } },
    };
    QStringList editorOffers;
    foreach (QWidget *w, mgr.m_editor->findChildren<QWidget *>())
    {
        const QString n = w->objectName();
        if (n.startsWith("profile") || n.startsWith("m_audio") || n.startsWith("m_srate")
            || n.startsWith("m_chans") || n.startsWith("m_level"))
            editorOffers << n;
    }
    editorOffers.removeDuplicates();
    QVERIFY2(editorOffers.count() >= editorCounterpart.count(), qPrintable(editorOffers.join(", ")));
    foreach (const QString &name, editorOffers)
    {
        QVERIFY2(editorCounterpart.contains(name),
                 qPrintable(QString("the Universes tab's editor offers %1 with no Devices counterpart listed").arg(name)));
        foreach (const QString &there, editorCounterpart.value(name))
            QVERIFY2(tree->m_connPane->findChild<QWidget *>(there) != nullptr,
                     qPrintable(QString("%1 is not in the Devices pane as %2").arg(name, there)));
    }

    /* And they work: a rate chosen in the pane is the setting the Universes
       tab reads; New and Delete follow the profile chosen. */
    QComboBox *rate = tree->m_connPane->findChild<QComboBox *>("connAudioRate");
    QSettings audio;
    const QVariant before = audio.value("audio/samplerate");
    rate->setCurrentIndex(rate->findText("48000"));
    QCOMPARE(QSettings().value("audio/samplerate").toInt(), 48000);
    rate->setCurrentIndex(rate->findText("44100"));
    QVERIFY(QSettings().value("audio/samplerate").isValid() == false);
    if (before.isValid())
        QSettings().setValue("audio/samplerate", before);
    QPushButton *del = tree->m_connPane->findChild<QPushButton *>("connProfileDelete");
    QPushButton *neu = tree->m_connPane->findChild<QPushButton *>("connProfileNew");
    QVERIFY(neu != nullptr && neu->isEnabled());
    tree->m_connPane->m_profileCombo->setCurrentIndex(0);
    QVERIFY(del->isEnabled() == false);                     // no profile chosen: nothing to delete
}

/** Every branch of the tree says what it is; an empty one says why. */
static void checkBranchesExplained(ConnectionsTree &tree, const QString &where)
{
    tree.m_showUnused->setChecked(true);
    tree.refresh();
    QTreeWidget *t = tree.m_tree;
    QList<QTreeWidgetItem *> level;
    for (int i = 0; i < t->topLevelItemCount(); i++)
    {
        level << t->topLevelItem(i);
        for (int c = 0; c < t->topLevelItem(i)->childCount(); c++)
            level << t->topLevelItem(i)->child(c);
    }
    QVERIFY2(level.isEmpty() == false, qPrintable(where + ": an empty tree says nothing"));
    foreach (QTreeWidgetItem *it, level)
    {
        const int k = it->data(COL_NAME, ROLE_KIND).toInt();
        const bool branch = k == 1 || k == 2 || k == 8 || k == 9 || k == 0;     // plugin, line, host, show control, folder
        if (branch == false)
            continue;
        const QString name = where + ": " + it->text(COL_NAME);
        QVERIFY2(it->toolTip(COL_NAME).isEmpty() == false, qPrintable(name + " has no tooltip"));
        QVERIFY2(it->childCount() > 0, qPrintable(name + " is empty and says nothing"));
        if (it->childCount() == 1 && it->child(0)->data(COL_NAME, ROLE_KIND).toInt() == 14)
            QVERIFY2(it->child(0)->text(COL_NAME).isEmpty() == false, qPrintable(name + ": a blank placeholder"));
    }
}

void ConnectionsTree_Test::everyConnectionsBranchIsExplained()
{
    // An empty show: the plugin, nothing patched.
    {
        ConnectionsTree tree(m_doc);
        tree.show();
        checkBranchesExplained(tree, "empty show");
    }
    // A sample show: a node, patched universes, an input.
    IOPluginStub *stub = fourPortNode(m_doc);
    InputOutputMap *iom = m_doc->inputOutputMap();
    QVERIFY(iom->setOutputPatch(0, stub->name(), "", 1, false, 0));
    QVERIFY(iom->setInputPatch(2, stub->name(), QString(), 0));
    ConnectionsTree tree(m_doc);
    tree.show();
    checkBranchesExplained(tree, "sample show");
}

/****************************************************************************
 * Pictures: By universe (QLC_SHOT_DIR)
 ****************************************************************************/


/* With QLC_SHOT_DIR: Connections ▸ By universe, a universe selected, at three
   sizes, light and dark: Art-Net to a node, one whose node stopped
   answering, a WLED known by its MAC and one by its IP, an sACN patch whose
   protocol is not here. QLC_SHOT_PREFIX names them ("after" by default). */
void ConnectionsTree_Test::byUniverseShots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR not set");
    QDir().mkpath(dir);
    const QString prefix = qEnvironmentVariable("QLC_SHOT_PREFIX", QStringLiteral("after"));

    IOPluginStub *stub = fourPortNode(m_doc);
    stub->m_nameOverride = "ArtNet";
    stub->m_lineNames = QStringList() << "127.0.0.1" << "172.18.2.17";
    m_doc->ioPluginCache()->m_plugins << new ShotWled;    // the cache deletes it
    InputOutputMap *iom = m_doc->inputOutputMap();
    const char *names[] = { "U01-Office", "U02-UST", "U03-T2-Ext", "U04-Staff", "U05-Lantern", "U06-Haze" };
    for (int i = 0; i < 6; i++)
        iom->setUniverseName(i, names[i]);
    ConnectionsTree tree(m_doc);
    iom->setTargetAlias("172.18.2.50", "T1 DMX");
    for (quint32 u = 0; u < 3; u++)
    {
        QVERIFY(iom->setOutputPatch(u, stub->name(), "", 1, false, 0));
        QVERIFY(tree.applyTarget(u, stub->name(), 1, u == 2 ? "172.18.2.61" : "172.18.2.50", u));
    }
    stub->m_outputProblems[2] = QStringList()
        << "Art-Net node 172.18.2.61: stopped answering since 20:14";
    QVERIFY(iom->setOutputPatch(3, "WLED", "", 0, false, 0));
    iom->universe(3)->outputPatch(0)->setPluginParameter("outputIP", "172.18.2.187");
    QVERIFY(iom->setOutputPatch(4, "WLED", "", 0, false, 0));
    iom->universe(4)->outputPatch(0)->setPluginParameter("outputIP", "172.18.2.50");
    Fixture *fx = new Fixture(m_doc);
    fx->setName("Staff");
    fx->setChannels(15);
    fx->setUniverse(3);
    fx->setAddress(0);
    fx->setIPAddress("172.18.2.187");
    fx->setMacAddress("e08cfef992e0");
    QVERIFY(m_doc->addFixture(fx));
    Universe::OfflinePatch gone;
    gone.tag = Universe::OutputPatchTag;
    gone.plugin = "E1.31";
    gone.uid = "172.18.2.17";
    gone.line = 0;
    iom->loadPatch(5, gone);

    tree.m_showUnused->setChecked(false);
    tree.m_byUniverse->setChecked(true);
    tree.show();
    QVERIFY(QTest::qWaitForWindowExposed(&tree));
    tree.m_refreshTimer->stop();
    tree.refresh();
    if (QTreeWidgetItem *first = tree.m_tree->topLevelItem(0))
    {
        tree.m_tree->setCurrentItem(first);
        first->setSelected(true);
    }

    const QPalette light = QApplication::palette();
    QPalette dark = light;
    dark.setColor(QPalette::Window, QColor(37, 37, 38));
    dark.setColor(QPalette::Base, QColor(30, 30, 30));
    dark.setColor(QPalette::AlternateBase, QColor(45, 45, 48));
    dark.setColor(QPalette::Button, QColor(51, 51, 55));
    dark.setColor(QPalette::WindowText, QColor(212, 212, 212));
    dark.setColor(QPalette::Text, QColor(212, 212, 212));
    dark.setColor(QPalette::ButtonText, QColor(212, 212, 212));
    dark.setColor(QPalette::Highlight, QColor(38, 79, 120));
    dark.setColor(QPalette::HighlightedText, Qt::white);
    const QList<QSize> sizes { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) };
    for (int theme = 0; theme < 2; theme++)
    {
        QApplication::setPalette(theme == 0 ? light : dark);
        for (const QSize &z : sizes)
        {
            tree.resize(z);
            for (int i = 0; i < 5; i++)
                QApplication::processEvents();
            QTest::qWait(30);
            const QString file = QStringLiteral("%1-byuniverse-%2-%3x%4.png")
                                     .arg(prefix, theme == 0 ? "light" : "dark")
                                     .arg(z.width()).arg(z.height());
            QVERIFY(tree.grab().save(QDir(dir).filePath(file)));
        }
    }

    /* Every column shown and the list scrolled to its right end: the
       input side read beside the universe's name, which stays put. */
    foreach (const QString &key, ConnectionsTree::universeColumnKeys())
        tree.setUniverseColumnShown(key, true);
    for (int theme = 0; theme < 2; theme++)
    {
        QApplication::setPalette(theme == 0 ? light : dark);
        for (const QSize &z : sizes)
        {
            tree.resize(z);
            for (int i = 0; i < 5; i++)
                QApplication::processEvents();
            QScrollBar *bar = tree.m_tree->horizontalScrollBar();
            bar->setValue(bar->maximum());
            for (int i = 0; i < 5; i++)
                QApplication::processEvents();
            QTest::qWait(30);
            const QString file = QStringLiteral("%1-byuniverse-scrolled-%2-%3x%4.png")
                                     .arg(prefix, theme == 0 ? "light" : "dark")
                                     .arg(z.width()).arg(z.height());
            QVERIFY(tree.grab().save(QDir(dir).filePath(file)));
            bar->setValue(0);
        }
    }
    QApplication::setPalette(light);
}

/* With QLC_SHOT_DIR: Connections ▸ right-click a controller (the menu over
   the list), and the Controller Test it opens, two pads of one model and a
   DualShock 4 connected, at 1024x640, 1280x800 and 1920x1080.
   QLC_SHOT_PREFIX names them ("after" by default). */
void ConnectionsTree_Test::controllerJobsShots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR not set");
    QDir().mkpath(dir);
    const QString prefix = qEnvironmentVariable("QLC_SHOT_PREFIX", QStringLiteral("after"));

    const QString pad = QStringLiteral("Wireless Controller");
    const QString ds4 = QStringLiteral("DUALSHOCK 4 Wireless Controller (DE:4C:09:77:77:93)");
    IOPluginStub *stub = stubOf(m_doc);
    stub->m_linesAreHardware = true;
    stub->m_lineNames = QStringList() << pad << pad << ds4;
    stub->m_connectionInfo = { { 0, QStringLiteral("USB \u00B7 Xbox Wireless Controller (045E:0B12)") },
                               { 1, QStringLiteral("USB \u00B7 Xbox Wireless Controller (045E:0B12)") },
                               { 2, QStringLiteral("Bluetooth \u00B7 DualShock 4 (054C:09CC)") } };
#if __has_include("controllerjobs.h")
    stub->m_lineLocations = { { 0, QStringLiteral("USB 14200000") }, { 1, QStringLiteral("USB 14300000") } };
#endif
    auto restore = qScopeGuard([stub]() {
        stub->m_connectionInfo.clear();
#if __has_include("controllerjobs.h")
        stub->m_lineLocations.clear();
#endif
        if (ControllerTestPanel *d = ControllerTestPanel::instance())
            d->window()->close();
        QApplication::processEvents();
    });
    InputOutputMap *iom = m_doc->inputOutputMap();
    iom->setUniverseName(0, QStringLiteral("U01-Pads"));
    QVERIFY(iom->setInputPatch(0, stub->name(), QString(), 0));
    QVERIFY(iom->addInputSlotDevice(0, stub->name(), ds4));

    ConnectionsTree tree(m_doc);
    tree.show();
    QVERIFY(QTest::qWaitForWindowExposed(&tree));
    tree.m_refreshTimer->stop();
    tree.refresh();
    tree.m_tree->expandAll();
    QTreeWidgetItem *row = NULL;
    foreach (QTreeWidgetItem *it, allItems(tree.m_tree))
        if (it->data(COL_NAME, ROLE_KIND).toInt() == 11 && it->text(COL_NAME).endsWith(ds4))  // KIND_SLOTDEVICE
            row = it;
    QVERIFY(row != NULL);

    const QList<QSize> sizes { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) };
    for (const QSize &z : sizes)
    {
        tree.resize(z);
        for (int i = 0; i < 5; i++)
            QApplication::processEvents();
        tree.m_tree->scrollToItem(row);
        tree.m_tree->setCurrentItem(row);
        const QRect rect = tree.m_tree->visualItemRect(row);
        const QPoint at = rect.center();
        QImage shot;
        QTimer::singleShot(50, [&tree, &shot]() {
            QMenu *m = qobject_cast<QMenu *>(QApplication::activePopupWidget());
            if (m == NULL)
                return;
            for (QAction *a : m->actions())
                if (a->text().startsWith(QStringLiteral("Set Up in Control Surfaces")))
                    m->setActiveAction(a);
            QApplication::processEvents();
            shot = tree.grab().toImage();
            QPainter p(&shot);
            const QPoint where = tree.mapFromGlobal(m->mapToGlobal(QPoint(0, 0)));
            p.drawPixmap(where, m->grab());
            p.end();
            m->close();
        });
        tree.slotContextMenu(at);
        QApplication::processEvents();
        QVERIFY(!shot.isNull());
        const QString file = QStringLiteral("%1-connections-controller-menu-%2x%3.png")
                                 .arg(prefix).arg(z.width()).arg(z.height());
        QVERIFY(shot.save(QDir(dir).filePath(file)));
    }

    /* Control ▸ Control Surfaces… on the second of the two (its row, its
       jobs), then with its test on. */
    ControlSurfacesWindow *win = ControlSurfacesWindow::open(m_doc, nullptr, ControlSurfacesWindow::BoardsTab);
    QVERIFY(win->boards()->selectController(stub->name(), pad));
    for (int i = 0; i < win->boards()->rowCount(); ++i)
        if (win->boards()->board(i).pad && win->boards()->board(i).line == 1)
            win->boards()->setCurrentRow(i);
    for (const char *what : { "controller-page", "controller-test" })
    {
        if (QLatin1String(what) == QLatin1String("controller-test"))
            QVERIFY(win->boards()->startTest() != nullptr);
        for (const QSize &z : sizes)
        {
            win->resize(z);
            for (int i = 0; i < 5; i++)
                QApplication::processEvents();
            QTest::qWait(30);
            const QString file = QStringLiteral("%1-%2-%3x%4.png")
                                     .arg(prefix, QLatin1String(what)).arg(z.width()).arg(z.height());
            QVERIFY(win->grab().save(QDir(dir).filePath(file)));
        }
    }
    win->close();
}


void ConnectionsTree_Test::operateLocksTheConnectionsTab()
{
    InputOutputManager mgr(nullptr, m_doc);
    mgr.resize(1000, 700);
    mgr.show();
    QVERIFY(QTest::qWaitForWindowExposed(&mgr));
    PatchLock *lock = PatchLock::of(&mgr);
    QVERIFY(lock != nullptr);
    const QString tip = PatchLock::sentence();
    QVERIFY(!lock->bar()->isVisibleTo(&mgr));
    QVERIFY(mgr.m_addUniverseAction->isEnabled());

    auto shots = [](QWidget *w, const QString &prefix) {
        const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
        if (dir.isEmpty())
            return;
        QDir().mkpath(dir);
        const QSize was = w->size();
        for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
        {
            w->resize(sz);
            QTest::qWait(50);
            w->grab().save(QString("%1/%2-%3x%4.png").arg(dir, prefix).arg(sz.width()).arg(sz.height()));
        }
        w->resize(was);
        QTest::qWait(20);
    };
    shots(&mgr, "connections-design");
    m_doc->setMode(Doc::Operate);
    shots(&mgr, "connections-operate-locked");
    QVERIFY(lock->bar()->isVisibleTo(&mgr));
    for (QAction *a : { mgr.m_addUniverseAction, mgr.m_deleteUniverseAction, mgr.m_undoPatchAction })
    {
        QVERIFY2(!a->isEnabled(), qPrintable(a->text()));
        QCOMPARE(a->toolTip(), tip);
    }
    QVERIFY(!mgr.m_uniNameEdit->isEnabled());
    QVERIFY(!mgr.m_uniPassthroughCheck->isEnabled());
    QCOMPARE(mgr.m_uniPassthroughCheck->toolTip(), tip);
    // The patch menu's items (the tree's context menus): greyed with the sentence.
    QMenu menu(&mgr);
    QAction *patch = menu.addAction("Patch a Universe to This Port…");
    QAction *del = menu.addAction("Delete Universe…");
    QAction *plist = menu.addAction("Patch List for U1…");
    menu.show();
    QVERIFY(QTest::qWaitForWindowExposed(&menu));
    QVERIFY(!patch->isEnabled() && !del->isEnabled());
    QCOMPARE(del->toolTip(), tip);
    QVERIFY(plist->isEnabled());
    menu.close();
    // Reading stays: the view toggles.
    QCheckBox *byUni = mgr.findChild<QCheckBox *>("connectionsByUniverse");
    QVERIFY(byUni != nullptr && byUni->isEnabled());

    QSignalSpy spy(lock, &PatchLock::designRequested);
    QTest::mouseClick(lock->designButton(), Qt::LeftButton);
    QCOMPARE(spy.count(), 1);

    m_doc->setMode(Doc::Design);
    QVERIFY(!lock->bar()->isVisibleTo(&mgr));
    QVERIFY(mgr.m_addUniverseAction->isEnabled());
    QVERIFY(mgr.m_uniNameEdit->isEnabled());
    QVERIFY(mgr.m_uniPassthroughCheck->toolTip() != tip);
}

/* The show's own lock: Connections cannot be edited in Design either, until
   Unlock; Rescan and the views stay. */
void ConnectionsTree_Test::theShowsLockHoldsInDesign()
{
    InputOutputManager mgr(nullptr, m_doc);
    mgr.resize(1000, 700);
    mgr.show();
    QVERIFY(QTest::qWaitForWindowExposed(&mgr));
    PatchLock *lock = PatchLock::of(&mgr);
    QVERIFY(lock != nullptr);
    const QString tip = PatchLock::showSentence();
    QToolButton *button = mgr.findChild<QToolButton *>("connLock");
    QVERIFY(button != nullptr);
    QVERIFY(button->isVisibleTo(&mgr));
    auto shots = [](QWidget *w, const QString &prefix) {
        const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
        if (dir.isEmpty())
            return;
        QDir().mkpath(dir);
        const QSize was = w->size();
        for (const QSize &sz : { QSize(1024, 640), QSize(1440, 900) })
        {
            w->resize(sz);
            QTest::qWait(50);
            w->grab().save(QString("%1/%2-%3x%4.png").arg(dir, prefix).arg(sz.width()).arg(sz.height()));
        }
        w->resize(was);
        QTest::qWait(20);
    };
    shots(&mgr, "connections-unlocked");

    button->click();
    QVERIFY(m_doc->operateSettings()->lockPatch());
    shots(&mgr, "connections-show-locked");
    QVERIFY(lock->bar()->isVisibleTo(&mgr));
    QVERIFY(lock->unlockButton()->isVisibleTo(&mgr));
    QVERIFY(!button->isVisibleTo(&mgr));
    for (QAction *a : { mgr.m_addUniverseAction, mgr.m_deleteUniverseAction, mgr.m_undoPatchAction })
    {
        QVERIFY2(!a->isEnabled(), qPrintable(a->text()));
        QCOMPARE(a->toolTip(), tip);
    }
    QVERIFY(!mgr.m_uniNameEdit->isEnabled());
    QVERIFY(!mgr.m_uniPassthroughCheck->isEnabled());
    // Looking for devices and the views stay.
    QPushButton *rescan = mgr.findChild<QPushButton *>("connRescan");
    QVERIFY(rescan != nullptr && rescan->isEnabled());
    QCheckBox *byUni = mgr.findChild<QCheckBox *>("connectionsByUniverse");
    QVERIFY(byUni != nullptr && byUni->isEnabled());
    // The page's own updates leave the edits off.
    mgr.updateList();
    QVERIFY(!mgr.m_uniNameEdit->isEnabled());
    QVERIFY(!mgr.m_addUniverseAction->isEnabled());

    // Going on in Operate, and out of it, keeps the show's lock.
    m_doc->setMode(Doc::Operate);
    QVERIFY(!rescan->isEnabled());
    m_doc->setMode(Doc::Design);
    QVERIFY(rescan->isEnabled());
    QVERIFY(!mgr.m_uniNameEdit->isEnabled());

    QTest::mouseClick(lock->unlockButton(), Qt::LeftButton);
    QVERIFY(!m_doc->operateSettings()->lockPatch());
    QVERIFY(!lock->bar()->isVisibleTo(&mgr));
    QVERIFY(button->isVisibleTo(&mgr));
    QVERIFY(mgr.m_addUniverseAction->isEnabled());
    QVERIFY(mgr.m_uniNameEdit->isEnabled());
    QVERIFY(mgr.m_uniPassthroughCheck->toolTip() != tip);
}
