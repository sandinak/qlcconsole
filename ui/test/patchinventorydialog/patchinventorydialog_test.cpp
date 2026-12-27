/*
  Q Light Controller Plus - Test Unit
  patchinventorydialog_test.cpp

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
#include <QStandardItemModel>
#include <QComboBox>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QLabel>
#include <QApplication>
#include <QMessageBox>
#include <QDialogButtonBox>
#include <QLineEdit>
#include <QTimer>
#include <functional>
#include <memory>

#define private public
#include "patchinventorydialog.h"
#include "universecombo.h"
#undef private
#include "scene.h"
#include <QCheckBox>
#include "monitorproperties.h"
#include "networktopology.h"
#include "inputoutputmap.h"
#include "qlcfixturedef.h"
#include "qlcfixturemode.h"
#include "qlcchannel.h"
#include "qlcfixturehead.h"
#include "fixture.h"
#include "fixturegroup.h"
#include "programmercontroller.h"
#include "venuecorrections.h"
#include "rigowner.h"
#include "doc.h"
#include "ioplugincache.h"
#include "outputpatch.h"
#include "patchplanner.h"
#include "iopluginstub.h"
#include "monitor.h"
#include <QTemporaryDir>
#include <functional>

#include "patchinventorydialog_test.h"

static Fixture *staged(Doc *doc, int channels, const QString &name)
{
    Fixture *f = new Fixture(doc);
    f->setChannels(channels);
    f->setPatched(false);
    f->setName(name);
    doc->addFixture(f);
    return f;
}

void PatchInventoryDialog_Test::init()
{
    m_doc = new Doc(this);
}

void PatchInventoryDialog_Test::cleanup()
{
    delete m_doc;
}

void PatchInventoryDialog_Test::opensOnAProposalForEveryStagedFixture()
{
    staged(m_doc, 8, "A");
    staged(m_doc, 8, "B");
    staged(m_doc, 8, "C");

    PatchInventoryDialog dlg(m_doc);
    QCOMPARE(dlg.m_table->rowCount(), 3);
    const QList<PatchPlanner::Assignment> plan = dlg.currentPlan();
    QCOMPARE(plan[0].address, quint32(0));
    QCOMPARE(plan[1].address, quint32(8));
    QCOMPARE(plan[2].address, quint32(16));
    QVERIFY(dlg.m_apply->isEnabled());
    QVERIFY2(dlg.m_summary->text().contains("3 fixture"), qPrintable(dlg.m_summary->text()));
}

void PatchInventoryDialog_Test::onlyTheGivenFixturesAreListed()
{
    Fixture *a = staged(m_doc, 8, "A");
    staged(m_doc, 8, "B");

    PatchInventoryDialog dlg(m_doc, QList<quint32>() << a->id());
    QCOMPARE(dlg.m_table->rowCount(), 1);
    QCOMPARE(dlg.currentPlan().first().fixtureId, a->id());
}

void PatchInventoryDialog_Test::universesArePickedByNameInNameOrder()
{
    // "select which U by a drop down vs an id .. sorted by location (which
    // should be by name)": numbers in names compare as numbers.
    InputOutputMap *io = m_doc->inputOutputMap();
    while (io->universesCount() < 4)
        QVERIFY(io->addUniverse());
    io->setUniverseName(0, "U12-SL");
    io->setUniverseName(1, "U3-SR");
    io->setUniverseName(2, "U03-Cyc");
    io->setUniverseName(3, "Booth");
    Fixture *a = staged(m_doc, 8, "A");

    PatchInventoryDialog dlg(m_doc);
    UniverseCombo *uni = qobject_cast<UniverseCombo *>(dlg.m_table->cellWidget(0, 5));
    QVERIFY(uni != nullptr);
    QStringList names;
    for (int i = 0; i < uni->count(); i++)
        names << uni->itemText(i);
    QCOMPARE(names.mid(0, 4), QStringList() << "Booth" << "U03-Cyc" << "U3-SR" << "U12-SL");
    QVERIFY2(names.at(4).startsWith("New universe 5"), qPrintable(names.join(", ")));

    // Chosen by name, patched to that universe.
    uni->setCurrentIndex(uni->findText("U3-SR"));
    QCOMPARE(dlg.currentPlan().first().universe, quint32(1));
    dlg.accept();
    QCOMPARE(a->universe(), quint32(1));

    // The Place control lists them the same way.
    PatchInventoryDialog again(m_doc);
    QCOMPARE(again.m_placeUni->itemText(0), QString("Booth"));
}

void PatchInventoryDialog_Test::editingIntoACollisionFlagsItAndBlocksApply()
{
    staged(m_doc, 8, "A");
    staged(m_doc, 8, "B");
    PatchInventoryDialog dlg(m_doc);
    QVERIFY(dlg.m_apply->isEnabled());

    // Put B on top of A.
    qobject_cast<QSpinBox *>(dlg.m_table->cellWidget(1, 6))->setValue(1);
    QVERIFY2(dlg.m_table->item(1, 8)->text().contains("CONFLICT"), qPrintable(dlg.m_table->item(1, 8)->text()));
    QVERIFY(!dlg.m_apply->isEnabled());
    QVERIFY(dlg.m_summary->text().contains("1 conflict"));

    // Move it clear again: applying is possible once more.
    qobject_cast<QSpinBox *>(dlg.m_table->cellWidget(1, 6))->setValue(9);
    QVERIFY(dlg.m_apply->isEnabled());
}

void PatchInventoryDialog_Test::applyPatchesTheFixtures()
{
    Fixture *a = staged(m_doc, 8, "A");
    Fixture *b = staged(m_doc, 8, "B");
    PatchInventoryDialog dlg(m_doc);
    qobject_cast<QSpinBox *>(dlg.m_table->cellWidget(1, 6))->setValue(101);   // hand-edit B

    dlg.accept();
    QVERIFY(a->isPatched() && b->isPatched());
    QCOMPARE(a->address(), quint32(0));
    QCOMPARE(b->address(), quint32(100));
    QCOMPARE(m_doc->fixtureForAddress(100), b->id());
}

void PatchInventoryDialog_Test::replanDiscardsEdits()
{
    staged(m_doc, 8, "A");
    staged(m_doc, 8, "B");
    PatchInventoryDialog dlg(m_doc);
    qobject_cast<QSpinBox *>(dlg.m_table->cellWidget(1, 6))->setValue(300);
    QCOMPARE(dlg.currentPlan()[1].address, quint32(299));
    dlg.slotReplan();
    QCOMPARE(dlg.currentPlan()[1].address, quint32(8));
}

static Fixture *stagedTwoMode(Doc *doc, int nCh1, int nCh2, int heads2, QLCFixtureMode **basicOut,
                              QLCFixtureMode **extOut)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test");
    def->setModel("TwoMode");
    QLCFixtureMode *basic = new QLCFixtureMode(def);
    basic->setName("Basic");
    QLCFixtureMode *ext = new QLCFixtureMode(def);
    ext->setName("Extended");
    for (int k = 0; k < qMax(nCh1, nCh2); k++)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(QString("Ch %1").arg(k));
        ch->setGroup(QLCChannel::Intensity);
        def->addChannel(ch);
        if (k < nCh1) basic->insertChannel(ch, k);
        if (k < nCh2) ext->insertChannel(ch, k);
    }
    QLCFixtureHead h1;
    for (int k = 0; k < nCh1; k++) h1.addChannel(quint32(k));
    basic->insertHead(-1, h1);
    for (int hd = 0; hd < heads2; hd++)
    {
        QLCFixtureHead h;
        h.addChannel(quint32(hd));
        ext->insertHead(-1, h);
    }
    def->addMode(basic);
    def->addMode(ext);
    Fixture *f = new Fixture(doc);
    f->setFixtureDefinition(def, basic);
    f->setName("TwoMode 1");
    f->setPatched(false);
    if (!doc->addFixture(f))
        return nullptr;
    *basicOut = basic;
    *extOut = ext;
    return f;
}

void PatchInventoryDialog_Test::aGenericDimmersChannelsAreChosenHere()
{
    Fixture *a = staged(m_doc, 4, "A");
    staged(m_doc, 4, "B");
    PatchInventoryDialog dlg(m_doc);
    QCOMPARE(dlg.currentPlan()[1].address, quint32(4));
    QVERIFY(dlg.m_apply->isEnabled());

    // Make A eight channels: it now runs into B, and the dialog says so.
    QSpinBox *sp = qobject_cast<QSpinBox *>(dlg.m_table->cellWidget(0, 2));
    QVERIFY2(sp != nullptr, "a generic dimmer should offer a channel count");
    QCOMPARE(sp->value(), 4);
    sp->setValue(8);
    QCOMPARE(dlg.m_table->item(0, 3)->text(), QString("8"));
    QVERIFY2(dlg.m_table->item(1, 8)->text().contains("CONFLICT"), qPrintable(dlg.m_table->item(1, 8)->text()));
    QVERIFY(!dlg.m_apply->isEnabled());

    // Re-plan keeps the footprint decision and moves B clear of it.
    dlg.slotReplan();
    QCOMPARE(qobject_cast<QSpinBox *>(dlg.m_table->cellWidget(0, 2))->value(), 8);
    QCOMPARE(dlg.currentPlan()[1].address, quint32(8));
    QVERIFY(dlg.m_apply->isEnabled());

    dlg.accept();
    QCOMPARE(a->channels(), quint32(8));
    QVERIFY(a->isPatched());
    QCOMPARE(m_doc->fixtureForAddress(7), a->id());
}

void PatchInventoryDialog_Test::aModeIsChosenFromTheDefinitionsModes()
{
    QLCFixtureMode *basic = nullptr, *ext = nullptr;
    Fixture *f = stagedTwoMode(m_doc, 4, 8, 1, &basic, &ext);
    QVERIFY(f != nullptr);

    PatchInventoryDialog dlg(m_doc);
    QComboBox *cb = qobject_cast<QComboBox *>(dlg.m_table->cellWidget(0, 2));
    QVERIFY2(cb != nullptr, "a multi-mode fixture should offer its modes");
    QCOMPARE(cb->count(), 2);
    QCOMPARE(dlg.m_table->item(0, 3)->text(), QString("4"));

    cb->setCurrentIndex(1);                                    // Extended
    QCOMPARE(dlg.m_table->item(0, 3)->text(), QString("8"));

    dlg.accept();
    QCOMPARE(f->fixtureMode(), ext);
    QCOMPARE(f->channels(), quint32(8));
    QVERIFY(f->isPatched());
}

void PatchInventoryDialog_Test::modesTheFixtureCannotMoveToAreOfferedButDisabled()
{
    QLCFixtureMode *basic = nullptr, *ext = nullptr;
    Fixture *f = stagedTwoMode(m_doc, 4, 8, 8, &basic, &ext);   // Extended: 8 heads vs 1
    QVERIFY(f != nullptr);
    // On Extended, with a group laying out its 8 heads: Basic would lose 2..8.
    f->setFixtureDefinition(f->fixtureDef(), ext);
    FixtureGroup *grp = new FixtureGroup(m_doc);
    grp->setName("Pixels");
    QVERIFY(m_doc->addFixtureGroup(grp));
    grp->setSize(QSize(8, 1));
    for (int h = 0; h < 8; ++h)
        grp->assignHead(QLCPoint(h, 0), GroupHead(f->id(), h));

    PatchInventoryDialog dlg(m_doc);
    QComboBox *cb = qobject_cast<QComboBox *>(dlg.m_table->cellWidget(0, 2));
    QVERIFY(cb != nullptr);
    QStandardItemModel *cm = qobject_cast<QStandardItemModel *>(cb->model());
    QVERIFY(cm != nullptr);
    QVERIFY(cm->item(1)->isEnabled());                          // where it already is
    QVERIFY2(!cm->item(0)->isEnabled(), "a mode losing heads a group uses must be disabled");
    QVERIFY(cm->item(0)->toolTip().contains("Pixels"));
}

void PatchInventoryDialog_Test::aSceneThatSetsChannelsLocksTheChannelCount()
{
    Fixture *a = staged(m_doc, 4, "Locked");
    Scene *sc = new Scene(m_doc);
    sc->setName("Hand Built");
    sc->setValue(a->id(), 1, 255);
    QVERIFY(m_doc->addFunction(sc));

    PatchInventoryDialog dlg(m_doc);
    QSpinBox *sp = qobject_cast<QSpinBox *>(dlg.m_table->cellWidget(0, 2));
    QVERIFY(sp != nullptr);
    QVERIFY2(!sp->isEnabled(), "a scene sets this fixture's channels by number");
    QVERIFY(sp->toolTip().contains("Hand Built"));
}

void PatchInventoryDialog_Test::replanKeepsTheModesChosen()
{
    QLCFixtureMode *basic = nullptr, *ext = nullptr;
    Fixture *f = stagedTwoMode(m_doc, 4, 8, 1, &basic, &ext);
    QVERIFY(f != nullptr);
    Fixture *d = staged(m_doc, 2, "Dimmer");

    PatchInventoryDialog dlg(m_doc);
    const int modeRow = dlg.currentPlan()[0].fixtureId == f->id() ? 0 : 1;
    qobject_cast<QComboBox *>(dlg.m_table->cellWidget(modeRow, 2))->setCurrentIndex(1);
    qobject_cast<QSpinBox *>(dlg.m_table->cellWidget(1 - modeRow, 2))->setValue(6);

    dlg.slotReplan();
    QCOMPARE(qobject_cast<QComboBox *>(dlg.m_table->cellWidget(modeRow, 2))->currentIndex(), 1);
    QCOMPARE(dlg.m_table->item(modeRow, 3)->text(), QString("8"));
    QCOMPARE(qobject_cast<QSpinBox *>(dlg.m_table->cellWidget(1 - modeRow, 2))->value(), 6);
    QCOMPARE(dlg.rowChannels(1 - modeRow), quint32(6));
    Q_UNUSED(d)
}

void PatchInventoryDialog_Test::changingOneRowsModeLeavesTheOthers()
{
    staged(m_doc, 2, "A");
    staged(m_doc, 2, "B");
    PatchInventoryDialog dlg(m_doc);
    qobject_cast<QSpinBox *>(dlg.m_table->cellWidget(1, 2))->setValue(12);   // B only
    QCOMPARE(dlg.m_table->item(0, 3)->text(), QString("2"));
    QCOMPARE(dlg.m_table->item(1, 3)->text(), QString("12"));

    // While the table is being filled, mode widgets settling do not re-enter.
    dlg.m_filling = true;
    qobject_cast<QSpinBox *>(dlg.m_table->cellWidget(0, 2))->setValue(20);
    QCOMPARE(dlg.m_table->item(0, 3)->text(), QString("2"));
    dlg.m_filling = false;
}

void PatchInventoryDialog_Test::aSingleModeFixtureShowsItsModeAsText()
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test");
    def->setModel("OneMode");
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("Only");
    QLCChannel *ch = new QLCChannel();
    ch->setName("Dimmer");
    ch->setGroup(QLCChannel::Intensity);
    def->addChannel(ch);
    mode->insertChannel(ch, 0);
    def->addMode(mode);
    Fixture *f = new Fixture(m_doc);
    f->setFixtureDefinition(def, mode);
    f->setPatched(false);
    QVERIFY(m_doc->addFixture(f));

    PatchInventoryDialog dlg(m_doc);
    QCOMPARE(dlg.m_table->cellWidget(0, 2), nullptr);          // nothing to choose
    QCOMPARE(dlg.m_table->item(0, 2)->text(), QString("Only"));
    QCOMPARE(dlg.m_table->item(0, 1)->text(), QString("OneMode"));
    QVERIFY(dlg.currentPlan().first().mode == nullptr);
    QCOMPARE(dlg.currentPlan().first().dimmerChannels, quint32(0));
}

void PatchInventoryDialog_Test::aCollisionWithTheShowIsFlaggedToo()
{
    Fixture *show = new Fixture(m_doc);
    show->setChannels(10);                                       // 1-10 already patched
    QVERIFY(m_doc->addFixture(show));
    staged(m_doc, 4, "New");

    PatchInventoryDialog dlg(m_doc);
    QCOMPARE(dlg.currentPlan().first().address, quint32(10));  // planned clear of it
    QVERIFY(dlg.m_apply->isEnabled());

    qobject_cast<QSpinBox *>(dlg.m_table->cellWidget(0, 6))->setValue(8);   // onto 8-11
    QVERIFY(dlg.m_table->item(0, 8)->text().contains("CONFLICT"));
    QVERIFY(!dlg.m_apply->isEnabled());
}

void PatchInventoryDialog_Test::newUniversesAndNotesAreSpelledOut()
{
    Fixture *f1 = staged(m_doc, 3, "Fence 1");
    f1->setConnection(Fixture::Network);
    f1->setIPAddress("172.18.2.41");
    Fixture *f2 = staged(m_doc, 3, "Fence 2");
    f2->setConnection(Fixture::Network);                          // no IP: the planner notes it
    // Every universe the show has is in use: a universe of its own is a new one.
    for (quint32 u = 0; u < m_doc->inputOutputMap()->universesCount(); ++u)
    {
        Fixture *busy = new Fixture(m_doc);
        busy->setChannels(1);
        busy->setUniverse(u);
        QVERIFY(m_doc->addFixture(busy));
    }

    PatchInventoryDialog dlg(m_doc);
    QCOMPARE(dlg.m_table->rowCount(), 2);
    for (int r = 0; r < 2; r++)
    {
        const QString st = dlg.m_table->item(r, 8)->text();
        QVERIFY2(st.startsWith("new universe"), qPrintable(st));
        const bool noIp = dlg.m_table->item(r, 0)->text() == "Fence 2";
        QCOMPARE(st.contains(" -- network fixture has no IP"), noIp);
        QCOMPARE(dlg.m_table->item(r, 4)->text(), noIp ? QString("Network") : QString("Network 172.18.2.41"));
    }
    QVERIFY2(dlg.m_summary->text().contains("2 new universe"), qPrintable(dlg.m_summary->text()));
}

void PatchInventoryDialog_Test::problemsDuringApplyAreReported()
{
    // A network fixture with nothing to carry it: it patches, but the user is
    // told no interface here reaches it.
    Fixture *f = staged(m_doc, 3, "Fence 1");
    f->setConnection(Fixture::Network);
    f->setIPAddress("172.18.2.41");

    QString shown;
    auto poll = std::make_shared<std::function<void()>>();
    *poll = [&shown, poll]() {
        QMessageBox *box = qobject_cast<QMessageBox *>(modalOrFixtureEditor());
        if (box == nullptr)
        {
            QTimer::singleShot(10, *poll);
            return;
        }
        shown = box->text();
        box->accept();
    };
    QTimer::singleShot(0, *poll);

    PatchInventoryDialog dlg(m_doc);
    dlg.accept();
    QVERIFY(f->isPatched());
    QVERIFY2(shown.contains("Patched 1 fixture") && shown.contains("no Art-Net or sACN interface"),
             qPrintable(shown));
    QCOMPARE(dlg.result(), int(QDialog::Accepted));
}

static NetworkNode nodeAt(const char *name, double x, double y, const QList<quint32> &unis)
{
    NetworkNode n;
    n.name = name;
    n.placed = true;
    n.posX = x;
    n.posY = y;
    foreach (quint32 u, unis)
    {
        NetworkPort p;
        p.universe = u;
        n.ports << p;
    }
    return n;
}

static Fixture *placed(Doc *doc, const QString &name, double x, double y)
{
    Fixture *f = staged(doc, 4, name);
    doc->monitorProperties()->setFixturePosition(f->id(), 0, 0, QVector3D(float(x * 1000), float(y * 1000), 0));
    return f;
}

static int rowOf(PatchInventoryDialog &dlg, quint32 fid)
{
    for (int r = 0; r < dlg.m_table->rowCount(); r++)
        if (dlg.m_table->item(r, 0)->data(Qt::UserRole).toUInt() == fid)
            return r;
    return -1;
}

void PatchInventoryDialog_Test::nearestNodeProposalsShowWhereTheyGoAndApply()
{
    m_doc->networkTopology()->nodes() << nodeAt("SR Node", 0, 0, { 0 })
                                      << nodeAt("SL Node", 10, 0, { 1 });
    Fixture *t1 = placed(m_doc, "T1", 1, 0);
    Fixture *t4 = placed(m_doc, "T4", 9, 0);

    PatchInventoryDialog dlg(m_doc);
    QVERIFY(dlg.m_proximity->isEnabled() && dlg.m_proximity->isChecked());
    const int r1 = rowOf(dlg, t1->id()), r4 = rowOf(dlg, t4->id());
    // How far, in Settings > Units (feet and inches unless chosen).
    QVERIFY2(dlg.m_table->item(r1, 7)->text() == QString::fromUtf8("SR Node · port 1 · 3' 3\""),
             qPrintable(dlg.m_table->item(r1, 7)->text()));
    QVERIFY2(dlg.m_table->item(r4, 7)->text().startsWith(QString::fromUtf8("SL Node · port 1")),
             qPrintable(dlg.m_table->item(r4, 7)->text()));

    dlg.accept();
    QCOMPARE(t1->universe(), quint32(0));
    QCOMPARE(t4->universe(), quint32(1));
}

/* The stub, called what the real plugin is (@p name), with an interface
   per entry of @p subnets ("address/prefix", as the real plugin's
   interfaces): lineForUnicast() finds the one on a node's network. */
static IOPluginStub *stubNamed(Doc *doc, const QString &name, const QStringList &subnets)
{
    doc->ioPluginCache()->load(QDir(TEST_STUB_DIR, "*iopluginstub*"));
    IOPluginStub *stub = nullptr;
    foreach (QLCIOPlugin *p, doc->ioPluginCache()->plugins())
        if (p->inherits("IOPluginStub"))
            stub = static_cast<IOPluginStub *>(p);
    if (stub == nullptr)
        return nullptr;
    stub->m_nameOverride = name;
    stub->m_lineSubnets = subnets;
    return stub;
}

/* An Art-Net universe 1 already out on line 0 (192.168.1.x, the office),
   and an interface on 10.0.0.x (the show network) on line 1. */
static bool artNetOnUniverse0(Doc *doc, const QStringList &subnets = { "192.168.1.2/24", "10.0.0.2/24" })
{
    if (stubNamed(doc, "ArtNet", subnets) == nullptr)
        return false;
    return doc->inputOutputMap()->setOutputPatch(0, "ArtNet", QString(), 0);
}

static bool noOutput(Doc *doc, quint32 u)
{
    OutputPatch *op = doc->inputOutputMap()->outputPatch(u);
    return op == nullptr || op->pluginName().isEmpty();
}

void PatchInventoryDialog_Test::applySendsTheUniverseToItsNode()
{
    // Patch, then no second by-hand job in Connections: the node's universe
    // goes out to the node (workflow evaluation 2026-12-05, F5).
    QVERIFY(artNetOnUniverse0(m_doc));
    NetworkNode node = nodeAt("SL Node", 10, 0, { 1 });
    node.ipHint = "10.0.0.7";
    m_doc->networkTopology()->nodes() << node;
    Fixture *t4 = placed(m_doc, "T4", 9, 0);
    QVERIFY(noOutput(m_doc, 1));

    PatchInventoryDialog dlg(m_doc);
    // Art-Net's own numbering, and what to check on a node not heard yet.
    const QString text = dlg.m_summary->text();
    QVERIFY2(text.contains(QString::fromUtf8("Outputs set: universe 2 → 10.0.0.7 (SL Node, Art-Net 0:0:1)")),
             qPrintable(text));
    QVERIFY2(text.contains("SL Node was not heard on the network: check that its port 1 listens on Art-Net 0:0:1"),
             qPrintable(text));
    const QString shotDir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!shotDir.isEmpty())
    {
        dlg.show();
        for (const QSize &sz : { QSize(1024, 640), QSize(1280, 800), QSize(1470, 956) })
        {
            dlg.resize(sz);
            QTest::qWait(50);
            dlg.grab().save(QStringLiteral("%1/patch-outputs-%2x%3.png").arg(shotDir).arg(sz.width()).arg(sz.height()));
        }
    }
    dlg.accept();
    QCOMPARE(t4->universe(), quint32(1));
    OutputPatch *op = m_doc->inputOutputMap()->outputPatch(1);
    QVERIFY(op != nullptr);
    QCOMPARE(op->pluginName(), QString("ArtNet"));
    // On the interface on the node's network, not the one universe 1 uses.
    QCOMPARE(op->output(), quint32(1));
    QCOMPARE(op->getPluginParameters().value("outputIP").toString(), QString("10.0.0.7"));
    // Universe 1 (Art-Net 0:0:0, the office rig) is not touched by it.
    QCOMPARE(m_doc->inputOutputMap()->outputPatch(0)->getPluginParameters().value("outputIP").toString(),
             QString());
}

void PatchInventoryDialog_Test::aNodeOffEveryInterfaceIsNeverSentTo()
{
    // Review MUST 1: universe 1's Art-Net line is on 192.168.1.x; a node at
    // 10.0.0.7 is not reached through it, and nothing here is on 10.0.0.x.
    QVERIFY(artNetOnUniverse0(m_doc, { "192.168.1.2/24" }));
    NetworkNode node = nodeAt("SL Node", 10, 0, { 1 });
    node.ipHint = "10.0.0.7";
    m_doc->networkTopology()->nodes() << node;
    Fixture *t4 = placed(m_doc, "T4", 9, 0);

    PatchPlanner pp(m_doc);
    QCOMPARE(pp.nodeOutputPlan(1, 1, 0).what, PatchPlanner::NodeOutputNoInterface);
    PatchInventoryDialog dlg(m_doc);
    QVERIFY2(!dlg.m_summary->text().contains("Outputs set"), qPrintable(dlg.m_summary->text()));
    QVERIFY2(dlg.m_summary->text().contains("this computer has no Art-Net interface on SL Node's network (10.0.0.7)"),
             qPrintable(dlg.m_summary->text()));
    dlg.accept();
    QCOMPARE(t4->universe(), quint32(1));
    QVERIFY(noOutput(m_doc, 1));
    QCOMPARE(pp.nodeOutputsSet(), 0);
}

void PatchInventoryDialog_Test::aMalformedNodeAddressIsNeverSentTo()
{
    // Review MUST 1: only a plain IPv4 host address, written in full.
    QVERIFY(artNetOnUniverse0(m_doc, { "10.0.0.2/24" }));
    NetworkNode node = nodeAt("SL Node", 10, 0, { 1 });
    m_doc->networkTopology()->nodes() << node;
    Fixture *t4 = placed(m_doc, "T4", 9, 0);
    PatchPlanner pp(m_doc);
    QCOMPARE(pp.apply(pp.plan({ t4->id() })), 1);
    QVERIFY(noOutput(m_doc, 1));

    // "10.0.7": Art-Net would splice it into the interface's own address.
    const QStringList bad = { "10.0.7", "10", "0.1.2.3", "127.0.0.1", "224.0.0.5", "239.255.0.1",
                              "255.255.255.255", "fe80::1", "::ffff:10.0.0.7", "node-7.local",
                              "10.0.0.07", "10.0.0.256", "10.0.0.7 SL", "10.0.0.0" };
    for (const QString &ip : bad)
    {
        m_doc->networkTopology()->nodes()[0].ipHint = ip;
        const PatchPlanner::NodeOutputPlan out = pp.nodeOutputPlan(1);
        QVERIFY2(out.what != PatchPlanner::NodeOutputSets && out.what != PatchPlanner::NodeOutputNone,
                 qPrintable(ip));
        QStringList problems;
        QCOMPARE(pp.routeNodeOutputs({ 1 }, &problems), 0);
        QVERIFY2(noOutput(m_doc, 1), qPrintable(ip));
        QVERIFY2(problems.size() == 1 && problems.first().contains(ip) && problems.first().contains("Connections"),
                 qPrintable(ip + ": " + problems.join("\n")));
    }
    // And a good one, after all that, is.
    m_doc->networkTopology()->nodes()[0].ipHint = " 10.0.0.7 ";
    QCOMPARE(pp.routeNodeOutputs({ 1 }), 1);
    QCOMPARE(m_doc->inputOutputMap()->outputPatch(1)->getPluginParameters().value("outputIP").toString(),
             QString("10.0.0.7"));
}

void PatchInventoryDialog_Test::broadcastIsTheInterfacesNotTheLastOctet()
{
    // Review SHOULD 1: on a /16, 10.0.0.255 is a device; 10.0.255.255 is
    // the broadcast and 10.0.0.0 the network itself.
    QVERIFY(artNetOnUniverse0(m_doc, { "10.0.0.2/16" }));
    NetworkNode node = nodeAt("SL Node", 10, 0, { 1 });
    m_doc->networkTopology()->nodes() << node;
    PatchPlanner pp(m_doc);
    auto what = [this, &pp](const char *ip) {
        m_doc->networkTopology()->nodes()[0].ipHint = ip;
        return pp.nodeOutputPlan(1).what;
    };
    QCOMPARE(what("10.0.0.255"), PatchPlanner::NodeOutputSets);
    QCOMPARE(what("10.0.255.255"), PatchPlanner::NodeOutputBroadcast);
    QCOMPARE(what("10.0.0.0"), PatchPlanner::NodeOutputBadIp);
    QCOMPARE(what("10.0.1.0"), PatchPlanner::NodeOutputSets);
}

void PatchInventoryDialog_Test::theNarrowestNetworkIsTheInterface()
{
    // Review SHOULD 2: a /8 listed first and a /24 inside it: the /24.
    QVERIFY(stubNamed(m_doc, "ArtNet", { "10.0.0.2/8", "10.0.7.2/24" }) != nullptr);
    NetworkNode node = nodeAt("SL Node", 10, 0, { 1 });
    node.ipHint = "10.0.7.9";
    m_doc->networkTopology()->nodes() << node;
    PatchPlanner pp(m_doc);
    const PatchPlanner::NodeOutputPlan out = pp.nodeOutputPlan(1);
    QCOMPARE(out.what, PatchPlanner::NodeOutputSets);
    QCOMPARE(out.lineIndex, quint32(1));
    m_doc->networkTopology()->nodes()[0].ipHint = "10.9.9.9";
    QCOMPARE(pp.nodeOutputPlan(1).lineIndex, quint32(0));
}

void PatchInventoryDialog_Test::anSacnNodeGetsSacnUnicast()
{
    // Review SHOULD 3: E1.31 finds its interface on the node's network too.
    QVERIFY(stubNamed(m_doc, "E1.31", { "10.0.0.2/24" }) != nullptr);
    NetworkNode node = nodeAt("Cyc Node", 10, 0, { 1 });
    node.transport = NetworkNode::sACN;
    node.ipHint = "10.0.0.20";
    m_doc->networkTopology()->nodes() << node;
    Fixture *t4 = placed(m_doc, "T4", 9, 0);

    PatchInventoryDialog dlg(m_doc);
    QVERIFY2(dlg.m_summary->text().contains(QString::fromUtf8("universe 2 → 10.0.0.20 (Cyc Node, sACN universe 2)")),
             qPrintable(dlg.m_summary->text()));
    dlg.accept();
    QCOMPARE(t4->universe(), quint32(1));
    OutputPatch *op = m_doc->inputOutputMap()->outputPatch(1);
    QVERIFY(op != nullptr);
    QCOMPARE(op->pluginName(), QString("E1.31"));
    QCOMPARE(op->getPluginParameters().value("multicast").toInt(), 0);
    QCOMPARE(op->getPluginParameters().value("ucastIP").toString(), QString("10.0.0.20"));
}

void PatchInventoryDialog_Test::anUnmovedFixturesUniverseIsSentToo()
{
    // Review SHOULD 4: what the summary says is what Apply does -- a
    // universe whose fixtures are already where the plan puts them.
    QVERIFY(artNetOnUniverse0(m_doc));
    NetworkNode node = nodeAt("SL Node", 10, 0, { 1 });
    node.ipHint = "10.0.0.7";
    m_doc->networkTopology()->nodes() << node;
    Fixture *t4 = placed(m_doc, "T4", 9, 0);
    QVERIFY(m_doc->patchFixtures({ Doc::FixturePatch{ t4->id(), 1, 0 } }));
    QVERIFY(noOutput(m_doc, 1));

    PatchInventoryDialog dlg(m_doc, { t4->id() });
    QVERIFY2(dlg.m_summary->text().contains("Outputs set: universe 2"), qPrintable(dlg.m_summary->text()));
    QVERIFY(dlg.m_apply->isEnabled());
    dlg.accept();
    QCOMPARE(t4->universe(), quint32(1));
    QVERIFY(!noOutput(m_doc, 1));
}

void PatchInventoryDialog_Test::undoTakesTheNodeOutputsAway()
{
    // Review SHOULD 5: the outputs Apply set go with one undo.
    QVERIFY(artNetOnUniverse0(m_doc));
    NetworkNode node = nodeAt("SL Node", 10, 0, { 1 });
    node.ipHint = "10.0.0.7";
    m_doc->networkTopology()->nodes() << node;
    Fixture *t4 = placed(m_doc, "T4", 9, 0);
    PatchPlanner pp(m_doc);
    QCOMPARE(pp.apply(pp.plan({ t4->id() })), 1);
    QCOMPARE(pp.nodeOutputsSet(), 1);
    QVERIFY(!noOutput(m_doc, 1));
    const std::function<void()> undo = pp.nodeOutputsUndo();
    QVERIFY(bool(undo));
    undo();
    QVERIFY(noOutput(m_doc, 1));
    // Universe 1's own output is as it was.
    QCOMPARE(m_doc->inputOutputMap()->outputPatch(0)->pluginName(), QString("ArtNet"));
}

void PatchInventoryDialog_Test::aUniverseOnTwoNodesGoesToNeither()
{
    // Review SHOULD 6: which node is meant is the person's to say.
    QVERIFY(artNetOnUniverse0(m_doc));
    NetworkNode a = nodeAt("SL Node", 10, 0, { 1 });
    a.ipHint = "10.0.0.7";
    NetworkNode b = nodeAt("SR Node", 0, 0, { 1 });
    b.ipHint = "10.0.0.8";
    m_doc->networkTopology()->nodes() << a << b;
    Fixture *t4 = placed(m_doc, "T4", 9, 0);

    PatchInventoryDialog dlg(m_doc);
    const QString text = dlg.m_summary->text();
    QVERIFY2(text.contains("Universe 2 is on 2 nodes on the plot (SL Node and SR Node): it is sent to neither"),
             qPrintable(text));
    QVERIFY2(!text.contains("Outputs set"), qPrintable(text));
    dlg.accept();
    QCOMPARE(t4->universe(), quint32(1));
    QVERIFY(noOutput(m_doc, 1));
}

void PatchInventoryDialog_Test::applyLeavesWhatItCannotAimAndSaysWhy()
{
    QVERIFY(artNetOnUniverse0(m_doc));
    NetworkNode noIp = nodeAt("No IP Node", 10, 0, { 1 });
    NetworkNode bcast = nodeAt("Broadcast Node", 20, 0, { 2 });
    bcast.ipHint = "10.0.0.255";
    NetworkNode usb = nodeAt("USB Box", 30, 0, { 3 });
    usb.transport = NetworkNode::Interface;
    usb.ipHint = "10.0.0.9";
    m_doc->networkTopology()->nodes() << noIp << bcast << usb;
    Fixture *a = placed(m_doc, "A", 10, 0);
    Fixture *b = placed(m_doc, "B", 20, 0);
    Fixture *c = placed(m_doc, "C", 30, 0);

    PatchPlanner pp(m_doc);
    QStringList problems;
    QCOMPARE(pp.apply(pp.plan({ a->id(), b->id(), c->id() }), &problems), 3);
    InputOutputMap *io = m_doc->inputOutputMap();
    for (quint32 u = 1; u <= 3; u++)
        QVERIFY2(noOutput(m_doc, u), qPrintable(QString::number(u)));
    // Said where the patch is shown, and again on asking.
    problems.clear();
    QCOMPARE(pp.routeNodeOutputs({ 1, 2, 3 }, &problems), 0);
    const QString all = problems.join("\n");
    QVERIFY2(all.contains("Universe 2 goes nowhere yet: No IP Node has no IP address"), qPrintable(all));
    QVERIFY2(all.contains("Universe 3 goes nowhere yet: Broadcast Node's address is a broadcast"), qPrintable(all));
    QVERIFY2(all.contains("Universe 4 is on USB Box"), qPrintable(all));
    QVERIFY2(all.contains("Connections"), qPrintable(all));
    Q_UNUSED(io)
}

void PatchInventoryDialog_Test::applyNeverChangesAnOutputSomebodySet()
{
    QVERIFY(artNetOnUniverse0(m_doc));
    InputOutputMap *io = m_doc->inputOutputMap();
    QVERIFY(io->setOutputPatch(1, "ArtNet", QString(), 0));
    io->outputPatch(1)->setPluginParameter("outputIP", "192.168.5.5");
    NetworkNode node = nodeAt("SL Node", 10, 0, { 1 });
    node.ipHint = "10.0.0.7";
    m_doc->networkTopology()->nodes() << node;
    Fixture *t4 = placed(m_doc, "T4", 9, 0);

    PatchPlanner pp(m_doc);
    QStringList problems;
    QCOMPARE(pp.apply(pp.plan({ t4->id() }), &problems), 1);
    QCOMPARE(io->outputPatch(1)->getPluginParameters().value("outputIP").toString(), QString("192.168.5.5"));
    QVERIFY2(problems.isEmpty(), qPrintable(problems.join("\n")));
    QCOMPARE(pp.nodeOutputsSet(), 0);
}

/* An Art-Net network fixture (not WLED), staged, at @p ip. */
static Fixture *netFixture(Doc *doc, const QString &name, const QString &ip)
{
    Fixture *f = staged(doc, 3, name);
    f->setConnection(Fixture::Network);
    f->setIPAddress(ip);
    return f;
}

/* A DMX fixture on universe 1, so the planner gives network fixtures
   universes of their own rather than that one. */
static void occupyUniverse0(Doc *doc)
{
    Fixture *f = staged(doc, 4, "Office Par");
    QVERIFY(doc->patchFixtures({ Doc::FixturePatch{ f->id(), 0, 0 } }));
}

static QString outputIp(Doc *doc, quint32 u)
{
    OutputPatch *op = doc->inputOutputMap()->outputPatch(u);
    return op == nullptr ? QString() : op->getPluginParameters().value("outputIP").toString();
}

void PatchInventoryDialog_Test::aNetworkFixtureWithNoIpOpensNoOutput()
{
    /* Review of F5, MUST 1 (A): it used to borrow universe 1's Art-Net line
       with no outputIP -- Art-Net broadcast at 0:0:0, on the office's
       interface. Nothing is opened, and it is said. */
    QVERIFY(artNetOnUniverse0(m_doc));
    occupyUniverse0(m_doc);
    Fixture *fence = netFixture(m_doc, "Fence 2", QString());

    PatchInventoryDialog dlg(m_doc, { fence->id() });
    const QString text = dlg.m_summary->text();
    QVERIFY2(!text.contains("Outputs set"), qPrintable(text));
    QVERIFY2(text.contains("network fixture Fence 2 has no IP address"), qPrintable(text));

    PatchPlanner pp(m_doc);
    QStringList problems;
    const QList<PatchPlanner::Assignment> plan = pp.plan({ fence->id() });
    QCOMPARE(pp.apply(plan, &problems), 1);
    QVERIFY(fence->isPatched());
    QVERIFY(fence->universe() != 0);
    QVERIFY2(noOutput(m_doc, fence->universe()), "no output opened for a fixture with no IP");
    QCOMPARE(pp.nodeOutputsSet(), 0);
    QVERIFY2(problems.join("\n").contains("Fence 2 has no IP address"), qPrintable(problems.join("\n")));
    // aimUniverseAt() itself opens nothing either.
    QString why;
    QVERIFY(!pp.aimUniverseAt(fence->universe(), QString(), &why));
    QVERIFY(noOutput(m_doc, fence->universe()));
}

void PatchInventoryDialog_Test::aNetworkFixtureGoesOutOnItsOwnNetwork()
{
    /* MUST 1 (B): universe 1 is out on the office's 192.168.1.x line; a
       fixture at 10.0.0.7 goes out the 10.0.0.x interface, not that one. */
    QVERIFY(artNetOnUniverse0(m_doc));
    occupyUniverse0(m_doc);
    Fixture *fence = netFixture(m_doc, "Fence 1", "10.0.0.7");
    PatchPlanner pp(m_doc);
    const QList<PatchPlanner::Assignment> plan = pp.plan({ fence->id() });
    const QList<PatchPlanner::NodeOutputPlan> outs = pp.outputPlans(plan);
    QCOMPARE(outs.size(), 1);
    QCOMPARE(outs.first().what, PatchPlanner::NodeOutputSets);
    QCOMPARE(outs.first().lineIndex, quint32(1));
    QStringList problems;
    QCOMPARE(pp.apply(plan, &problems), 1);
    QVERIFY2(problems.isEmpty(), qPrintable(problems.join("\n")));
    OutputPatch *op = m_doc->inputOutputMap()->outputPatch(fence->universe());
    QVERIFY(op != nullptr);
    QCOMPARE(op->pluginName(), QString("ArtNet"));
    QCOMPARE(op->output(), quint32(1));
    QCOMPARE(outputIp(m_doc, fence->universe()), QString("10.0.0.7"));
    // SHOULD 3: the output it opened goes with the patch's one undo.
    const std::function<void()> undo = pp.nodeOutputsUndo();
    QVERIFY(bool(undo));
    undo();
    QVERIFY(noOutput(m_doc, fence->universe()));
}

void PatchInventoryDialog_Test::aNetworkFixtureOffEveryInterfaceIsNeverSentTo()
{
    /* MUST 1 (B): nothing here is on 10.0.0.x -- not opened on the office
       line, and an Art-Net universe of its own out on that line is not
       re-aimed at it either. */
    QVERIFY(artNetOnUniverse0(m_doc, { "192.168.1.2/24" }));
    occupyUniverse0(m_doc);
    Fixture *fence = netFixture(m_doc, "Fence 1", "10.0.0.7");
    PatchPlanner pp(m_doc);
    QStringList problems;
    QCOMPARE(pp.apply(pp.plan({ fence->id() }), &problems), 1);
    QVERIFY(noOutput(m_doc, fence->universe()));
    QVERIFY2(problems.join("\n").contains("no Art-Net or sACN interface on network fixture Fence 1's network (10.0.0.7)"),
             qPrintable(problems.join("\n")));

    Fixture *step = netFixture(m_doc, "Step 1", "10.0.0.8");
    QList<PatchPlanner::Assignment> plan = pp.plan({ step->id() });
    plan.first().universe = 0;                         // steered onto the office's universe
    plan.first().address = 10;
    problems.clear();
    QCOMPARE(pp.apply(plan, &problems), 1);
    QCOMPARE(step->universe(), quint32(0));
    QCOMPARE(outputIp(m_doc, 0), QString());           // not aimed out of the office line
    QVERIFY2(problems.join("\n").contains("which is not on network fixture Step 1's network (10.0.0.8)"),
             qPrintable(problems.join("\n")));
}

void PatchInventoryDialog_Test::aMalformedOrBroadcastFixtureAddressIsNeverSentTo()
{
    // MUST 1 (C): never passed straight through to the plugin.
    QVERIFY(artNetOnUniverse0(m_doc));
    occupyUniverse0(m_doc);
    const QStringList bad = { "10.0.7", "10.0.0.255", "255.255.255.255", "10.0.0.0", "10.0.0.07",
                              "fence.local" };
    QList<quint32> ids;
    for (const QString &ip : bad)
        ids << netFixture(m_doc, "Fence " + ip, ip)->id();
    PatchPlanner pp(m_doc);
    const QList<PatchPlanner::Assignment> plan = pp.plan(ids);
    for (const PatchPlanner::NodeOutputPlan &out : pp.outputPlans(plan))
        QVERIFY2(out.what != PatchPlanner::NodeOutputSets, qPrintable(out.ip));
    QStringList problems;
    QCOMPARE(pp.apply(plan, &problems), bad.size());
    QCOMPARE(pp.nodeOutputsSet(), 0);
    const QString all = problems.join("\n");
    for (int i = 0; i < ids.size(); i++)
    {
        Fixture *fx = m_doc->fixture(ids.at(i));
        QVERIFY2(fx->isPatched() && fx->universe() != 0, qPrintable(bad.at(i)));
        QVERIFY2(noOutput(m_doc, fx->universe()), qPrintable(bad.at(i)));
        QVERIFY2(all.contains(QStringLiteral("\"%1\"").arg(bad.at(i))) || all.contains(QStringLiteral("(%1").arg(bad.at(i))),
                 qPrintable(bad.at(i) + ": " + all));
    }
    QVERIFY2(all.contains("broadcast address (10.0.0.255, on 10.0.0.0/24)"), qPrintable(all));
}

void PatchInventoryDialog_Test::aUniverseOnANetworkFixtureAndANodeShowsWhatApplyDoes()
{
    /* MUST 1 (D): the summary used to say "-> node IP" while Apply sent to
       the fixture's IP on the borrowed line. Now both say, and do, the
       fixture's IP on its own network's interface. */
    QVERIFY(artNetOnUniverse0(m_doc));
    NetworkNode node = nodeAt("SL Node", 10, 0, { 1 });
    node.ipHint = "10.0.0.7";
    m_doc->networkTopology()->nodes() << node;
    Fixture *fence = netFixture(m_doc, "Fence 1", "10.0.0.9");

    PatchInventoryDialog dlg(m_doc, { fence->id() });
    PatchPlanner::Assignment a = dlg.currentPlan().first();
    a.universe = 1;
    a.address = 0;
    dlg.setRowAddresses({ a });
    QCOMPARE(dlg.currentPlan().first().universe, quint32(1));
    const QString text = dlg.m_summary->text();
    QVERIFY2(text.contains(QString::fromUtf8("Outputs set: universe 2 → 10.0.0.9 (Fence 1, Art-Net 0:0:1)")),
             qPrintable(text));
    QVERIFY2(!text.contains(QString::fromUtf8("→ 10.0.0.7")), qPrintable(text));
    QVERIFY2(text.contains("Universe 2 is also on SL Node (10.0.0.7) on the plot"), qPrintable(text));
    dlg.accept();
    QCOMPARE(fence->universe(), quint32(1));
    OutputPatch *op = m_doc->inputOutputMap()->outputPatch(1);
    QVERIFY(op != nullptr);
    QCOMPARE(op->output(), quint32(1));
    QCOMPARE(outputIp(m_doc, 1), QString("10.0.0.9"));
    QCOMPARE(outputIp(m_doc, 0), QString());           // universe 1 untouched

    // A network fixture with no IP on that node's universe is reached by the node.
    Fixture *bare = netFixture(m_doc, "Fence 3", QString());
    m_doc->networkTopology()->nodes()[0].ports << NetworkPort();
    m_doc->networkTopology()->nodes()[0].ports.last().universe = 2;
    PatchPlanner pp(m_doc);
    QList<PatchPlanner::Assignment> plan = pp.plan({ bare->id() });
    plan.first().universe = 2;
    plan.first().address = 0;
    const QList<PatchPlanner::NodeOutputPlan> outs = pp.outputPlans(plan);
    QCOMPARE(outs.size(), 1);
    QCOMPARE(outs.first().what, PatchPlanner::NodeOutputSets);
    QCOMPARE(outs.first().ip, QString("10.0.0.7"));
    QCOMPARE(pp.apply(plan), 1);
    QCOMPARE(outputIp(m_doc, 2), QString("10.0.0.7"));
    QCOMPARE(m_doc->inputOutputMap()->outputPatch(2)->output(), quint32(1));
}

void PatchInventoryDialog_Test::aRowApplyWillNotMoveSetsNoOutput()
{
    /* NIT: the summary passed the proposed node port for every row; Apply
       claims it only for a row it moves. A channel count a scene locks is
       not changed, so the row does not move: no output either. */
    QVERIFY(artNetOnUniverse0(m_doc));
    NetworkNode node = nodeAt("SL Node", 10, 0, { InputOutputMap::invalidUniverse() });
    node.ipHint = "10.0.0.7";
    m_doc->networkTopology()->nodes() << node;
    Fixture *locked = placed(m_doc, "Locked", 9, 0);
    Scene *sc = new Scene(m_doc);
    sc->setValue(locked->id(), 1, 255);
    QVERIFY(m_doc->addFunction(sc));

    PatchPlanner::Assignment a;
    a.fixtureId = locked->id();
    a.universe = 1;
    a.address = 0;
    a.dimmerChannels = 6;                              // refused: the scene sets it by number
    a.nodeIndex = 0;
    a.portIndex = 0;
    a.claimsPort = true;
    PatchPlanner pp(m_doc);
    QVERIFY(pp.outputPlans({ a }).isEmpty());
    // Nor a hint for a row that does not claim the port.
    PatchPlanner::Assignment b = a;
    b.dimmerChannels = 0;
    b.claimsPort = false;
    QVERIFY(pp.outputPlans({ b }).isEmpty());

    QStringList problems;
    QCOMPARE(pp.apply({ a }, &problems), 0);
    QVERIFY(noOutput(m_doc, 1));
    QCOMPARE(pp.nodeOutputsSet(), 0);
}

/* Fence (at @p ip) steered onto universe @p u at @p address. */
static QList<PatchPlanner::Assignment> steered(Doc *doc, Fixture *fx, quint32 u, quint32 address)
{
    PatchPlanner pp(doc);
    QList<PatchPlanner::Assignment> plan = pp.plan({ fx->id() });
    plan.first().universe = u;
    plan.first().address = address;
    return plan;
}

void PatchInventoryDialog_Test::aReaimOnALineWithNoKnownNetworkIsRefused()
{
    /* Third review, SHOULD 1: universe 2 is Art-Net on a line whose
       interface is down (no network to tell): the wrong-network and
       broadcast checks used to be skipped, and 10.0.0.255 was aimed at --
       a broadcast once the cable was back. */
    QVERIFY(stubNamed(m_doc, "ArtNet", { "192.168.1.2/24", "10.0.0.2/24" }) != nullptr);
    InputOutputMap *io = m_doc->inputOutputMap();
    QVERIFY(io->setOutputPatch(1, "ArtNet", QString(), 2));    // line 3: no network known
    for (const QString &ip : { QString("10.0.0.255"), QString("10.0.0.7") })
    {
        Fixture *fence = netFixture(m_doc, "Fence " + ip, ip);
        PatchPlanner pp(m_doc);
        const QList<PatchPlanner::Assignment> plan = steered(m_doc, fence, 1, 0);
        const QList<PatchPlanner::NodeOutputPlan> outs = pp.outputPlans(plan);
        QCOMPARE(outs.size(), 1);
        QVERIFY2(outs.first().what == PatchPlanner::NodeOutputNoInterface, qPrintable(ip));
        QVERIFY2(outs.first().problem.contains("whose network this computer cannot tell"),
                 qPrintable(outs.first().problem));
        QStringList problems;
        QCOMPARE(pp.apply(plan, &problems), 1);
        QCOMPARE(outputIp(m_doc, 1), QString());
        QCOMPARE(pp.nodeOutputsSet(), 0);
        QVERIFY2(problems.join("\n").contains("cannot tell"), qPrintable(problems.join("\n")));
        m_doc->unpatchFixture(fence->id());
    }
}

void PatchInventoryDialog_Test::aReaimOutATunnelIsRefused()
{
    // Line 2 is a VPN on 10.0.7.x; the room's network is 10.0.0.0/16.
    IOPluginStub *stub = stubNamed(m_doc, "ArtNet", { "10.0.0.2/16", "10.0.7.2/24" });
    QVERIFY(stub != nullptr);
    stub->m_tunnelLines = { 1 };
    InputOutputMap *io = m_doc->inputOutputMap();
    QVERIFY(io->setOutputPatch(0, "ArtNet", QString(), 1));
    Fixture *fence = netFixture(m_doc, "Fence 1", "10.0.7.9");
    PatchPlanner pp(m_doc);
    const QList<PatchPlanner::Assignment> plan = steered(m_doc, fence, 0, 0);
    const QList<PatchPlanner::NodeOutputPlan> outs = pp.outputPlans(plan);
    QCOMPARE(outs.size(), 1);
    QCOMPARE(outs.first().what, PatchPlanner::NodeOutputNoInterface);
    QVERIFY2(outs.first().problem.contains("which is a VPN or not the interface"), qPrintable(outs.first().problem));
    QCOMPARE(pp.apply(plan), 1);
    QCOMPARE(outputIp(m_doc, 0), QString());

    // Not a tunnel: re-aimed.
    stub->m_tunnelLines.clear();
    m_doc->unpatchFixture(fence->id());
    QCOMPARE(pp.outputPlans(plan).first().what, PatchPlanner::NodeOutputSets);
}

void PatchInventoryDialog_Test::aReaimOnOneOfTwoLinesOnTheSameNetworkIsMade()
{
    /* Fourth review, MUST: Wi-Fi (line 1) and Ethernet (line 2) both on
       172.18.2.0/24, the universe out on the Ethernet line. Equally narrow:
       the first listed used to win, and every re-aim was refused as "a VPN
       or not the interface". */
    QVERIFY(stubNamed(m_doc, "ArtNet", { "172.18.2.31/24", "172.18.2.32/24" }) != nullptr);
    QVERIFY(m_doc->inputOutputMap()->setOutputPatch(0, "ArtNet", QString(), 1));
    Fixture *fence = netFixture(m_doc, "Fence 1", "172.18.2.40");
    PatchPlanner pp(m_doc);
    const QList<PatchPlanner::Assignment> plan = steered(m_doc, fence, 0, 0);
    const QList<PatchPlanner::NodeOutputPlan> outs = pp.outputPlans(plan);
    QCOMPARE(outs.size(), 1);
    QVERIFY2(outs.first().what == PatchPlanner::NodeOutputSets, qPrintable(outs.first().problem));
    QVERIFY(outs.first().reaim);
    QCOMPARE(pp.apply(plan), 1);
    QCOMPARE(outputIp(m_doc, 0), QString("172.18.2.40"));
    QCOMPARE(m_doc->inputOutputMap()->outputPatch(0)->output(), quint32(1));
}

void PatchInventoryDialog_Test::anOutputAlreadyAimedThereIsNotCalledShared()
{
    /* Fourth review, NIT: universe 1 already goes to the fence, and also
       carries the Office Par. Nothing is re-aimed, so nothing is cut: no
       "also feeds" problem. */
    QVERIFY(artNetOnUniverse0(m_doc, { "10.0.0.2/24" }));
    occupyUniverse0(m_doc);
    m_doc->inputOutputMap()->outputPatch(0)->setPluginParameter("outputIP", "10.0.0.7");
    Fixture *fence = netFixture(m_doc, "Fence 1", "10.0.0.7");
    PatchPlanner pp(m_doc);
    const QList<PatchPlanner::NodeOutputPlan> outs = pp.outputPlans(steered(m_doc, fence, 0, 10));
    QCOMPARE(outs.size(), 1);
    QVERIFY2(outs.first().what == PatchPlanner::NodeOutputSets, qPrintable(outs.first().problem));
    QVERIFY(!outs.first().problem.contains("also feeds"));
}

void PatchInventoryDialog_Test::aReaimNeverCutsWhatElseTheUniverseFeeds()
{
    /* SHOULD 3: universe 1 also feeds the Office Par; aiming it at the
       fence would leave the par dark. Not re-aimed, and said first. */
    QVERIFY(artNetOnUniverse0(m_doc, { "10.0.0.2/24" }));
    occupyUniverse0(m_doc);
    Fixture *fence = netFixture(m_doc, "Fence 1", "10.0.0.7");

    PatchInventoryDialog dlg(m_doc, { fence->id() });
    PatchPlanner::Assignment a = dlg.currentPlan().first();
    a.universe = 0;
    a.address = 10;
    dlg.setRowAddresses({ a });
    const QString text = dlg.m_summary->text();
    QVERIFY2(text.contains("Universe 1 also feeds 1 other fixture: not re-aimed at Fence 1 (10.0.0.7)"),
             qPrintable(text));
    QVERIFY2(!text.contains(QString::fromUtf8("→ 10.0.0.7")), qPrintable(text));

    PatchPlanner pp(m_doc);
    const QList<PatchPlanner::Assignment> plan = steered(m_doc, fence, 0, 10);
    const QList<PatchPlanner::NodeOutputPlan> outs = pp.outputPlans(plan);
    QCOMPARE(outs.size(), 1);
    QCOMPARE(outs.first().what, PatchPlanner::NodeOutputShared);
    QStringList problems;
    QCOMPARE(pp.apply(plan, &problems), 1);
    QCOMPARE(fence->universe(), quint32(0));
    QCOMPARE(outputIp(m_doc, 0), QString());           // still feeds the par
    QCOMPARE(pp.nodeOutputsSet(), 0);
    QVERIFY2(problems.join("\n").contains("also feeds 1 other fixture"), qPrintable(problems.join("\n")));
}

void PatchInventoryDialog_Test::aSecondPatchAtTheIpDoesNotHideTheCut()
{
    /* Review SHOULD: universe 1's first patch goes to a node at 10.0.0.50
       (feeding the Office Par), its second to 10.0.0.7. Moving a fixture at
       10.0.0.7 onto it re-aims the FIRST patch, so the Shared refusal must
       still fire and 10.0.0.50 must stay. */
    QVERIFY(artNetOnUniverse0(m_doc, { "10.0.0.2/24" }));
    occupyUniverse0(m_doc);
    m_doc->inputOutputMap()->outputPatch(0)->setPluginParameter("outputIP", "10.0.0.50");
    QVERIFY(m_doc->inputOutputMap()->setOutputPatch(0, "ArtNet", QString(), 1, false, 1,
                                                    { { "outputIP", "10.0.0.7" } }));
    QCOMPARE(m_doc->inputOutputMap()->outputPatchesCount(0), 2);
    QCOMPARE(outputIp(m_doc, 0), QString("10.0.0.50"));
    Fixture *fence = netFixture(m_doc, "Fence 1", "10.0.0.7");
    PatchPlanner pp(m_doc);
    const QList<PatchPlanner::Assignment> plan = steered(m_doc, fence, 0, 10);
    const QList<PatchPlanner::NodeOutputPlan> outs = pp.outputPlans(plan);
    QCOMPARE(outs.size(), 1);
    QCOMPARE(outs.first().what, PatchPlanner::NodeOutputShared);
    QStringList problems;
    pp.apply(plan, &problems);
    QCOMPARE(outputIp(m_doc, 0), QString("10.0.0.50"));
    QCOMPARE(pp.nodeOutputsSet(), 0);
}

void PatchInventoryDialog_Test::undoingAReaimPutsTheOldAddressBack()
{
    QVERIFY(artNetOnUniverse0(m_doc, { "10.0.0.2/24" }));
    m_doc->inputOutputMap()->outputPatch(0)->setPluginParameter("outputIP", "10.0.0.5");
    Fixture *fence = netFixture(m_doc, "Fence 1", "10.0.0.7");
    PatchPlanner pp(m_doc);
    const QList<PatchPlanner::Assignment> plan = steered(m_doc, fence, 0, 0);
    QCOMPARE(pp.outputPlans(plan).first().reaim, true);
    QCOMPARE(pp.apply(plan), 1);
    QCOMPARE(pp.nodeOutputsSet(), 1);
    QCOMPARE(outputIp(m_doc, 0), QString("10.0.0.7"));
    const std::function<void()> undo = pp.nodeOutputsUndo();
    QVERIFY(bool(undo));
    undo();
    QCOMPARE(outputIp(m_doc, 0), QString("10.0.0.5"));
    QCOMPARE(m_doc->inputOutputMap()->outputPatch(0)->pluginName(), QString("ArtNet"));
}

void PatchInventoryDialog_Test::oneUndoOnThePlotTakesThePatchAndEveryOutput()
{
    /* SHOULD 2 + 3: Apply through the dialog with the plot open, then the
       plot's own undo: the fixtures go back to staged and every output
       Apply set -- a plot node's and a network fixture's -- goes, in one
       step. */
    QVERIFY(artNetOnUniverse0(m_doc));
    occupyUniverse0(m_doc);
    NetworkNode node = nodeAt("SL Node", 10, 0, { 1 });
    node.ipHint = "10.0.0.7";
    m_doc->networkTopology()->nodes() << node;
    Fixture *t4 = placed(m_doc, "T4", 9, 0);
    Fixture *fence = netFixture(m_doc, "Fence 1", "10.0.0.9");

    QWidget parent;
    Monitor *mon = new Monitor(&parent, m_doc);
    QVERIFY(Monitor::instance() == mon);
    {
        PatchInventoryDialog dlg(m_doc);
        dlg.accept();
        QCOMPARE(dlg.result(), int(QDialog::Accepted));
    }
    QVERIFY(t4->isPatched() && fence->isPatched());
    const quint32 fu = fence->universe();
    QVERIFY(fu != 1 && fu != 0);
    QCOMPARE(outputIp(m_doc, 1), QString("10.0.0.7"));
    QCOMPARE(outputIp(m_doc, fu), QString("10.0.0.9"));
    QVERIFY(mon->canUndo());

    mon->undo();
    QVERIFY(!t4->isPatched());
    QVERIFY(!fence->isPatched());
    QVERIFY(noOutput(m_doc, 1));
    QVERIFY(noOutput(m_doc, fu));
    QCOMPARE(m_doc->inputOutputMap()->outputPatch(0)->pluginName(), QString("ArtNet"));
    delete mon;
}

void PatchInventoryDialog_Test::untickingNearestNodeProposesFirstFit()
{
    m_doc->networkTopology()->nodes() << nodeAt("SL Node", 10, 0, { 1 });
    Fixture *t4 = placed(m_doc, "T4", 9, 0);

    PatchInventoryDialog dlg(m_doc);
    QCOMPARE(dlg.currentPlan().first().universe, quint32(1));
    dlg.m_proximity->setChecked(false);                  // re-proposes on its own
    QCOMPARE(dlg.currentPlan().first().universe, quint32(0));
    QCOMPARE(dlg.currentPlan().first().nodeIndex, -1);
    QCOMPARE(dlg.m_table->item(rowOf(dlg, t4->id()), 7)->text(), QString::fromUtf8("—"));
}

void PatchInventoryDialog_Test::aHandEditedUniverseDropsTheProposedPort()
{
    // The node's only port is free: the proposal gives it a new universe.
    m_doc->networkTopology()->nodes()
        << nodeAt("SL Node", 10, 0, { 1, InputOutputMap::invalidUniverse() });
    Fixture *full = new Fixture(m_doc);
    full->setChannels(512);
    full->setUniverse(1);
    QVERIFY(m_doc->addFixture(full));                    // universe 2 is full
    Fixture *first = new Fixture(m_doc);
    first->setChannels(1);
    first->setUniverse(0);
    first->setAddress(511);
    QVERIFY(m_doc->addFixture(first));                   // universe 1 is in use (not free), at its end
    Fixture *t4 = placed(m_doc, "T4", 9, 0);

    PatchInventoryDialog dlg(m_doc);
    const int r = rowOf(dlg, t4->id());
    PatchPlanner::Assignment a = dlg.currentPlan().at(r);
    QVERIFY(a.claimsPort && a.portIndex == 1);
    QVERIFY2(dlg.m_table->item(r, 7)->text().contains("assigns the port"), qPrintable(dlg.m_table->item(r, 7)->text()));

    // Moved by hand to universe 1: no longer the free port's, and says what carries it.
    qobject_cast<UniverseCombo *>(dlg.m_table->cellWidget(r, 5))->setUniverse(0);
    a = dlg.currentPlan().at(r);
    QVERIFY(!a.claimsPort);
    QCOMPARE(a.nodeIndex, -1);
    QCOMPARE(dlg.m_table->item(r, 7)->text(), QString::fromUtf8("—"));   // nothing carries universe 1
    qobject_cast<UniverseCombo *>(dlg.m_table->cellWidget(r, 5))->setUniverse(1);
    QCOMPARE(dlg.m_table->item(r, 7)->text(), QString::fromUtf8("SL Node · port 1"));

    // Back to 1 and apply: the free port stays free.
    qobject_cast<UniverseCombo *>(dlg.m_table->cellWidget(r, 5))->setUniverse(0);
    dlg.accept();
    QCOMPARE(m_doc->networkTopology()->nodes().first().ports.at(1).universe,
             InputOutputMap::invalidUniverse());
}

void PatchInventoryDialog_Test::withNoNodesOnThePlotThereIsNothingToTick()
{
    NetworkNode unplaced = nodeAt("Somewhere", 0, 0, { 0 });
    unplaced.placed = false;
    m_doc->networkTopology()->nodes() << unplaced;
    placed(m_doc, "T1", 1, 0);
    PatchInventoryDialog dlg(m_doc);
    QVERIFY(!dlg.m_proximity->isEnabled());
    QVERIFY(!dlg.m_proximity->isChecked());
    QVERIFY(dlg.m_proximity->toolTip().contains("Place network nodes"));
}

/* Two like trusses, T-2's bars one channel off T-1's: Match on T-1 puts
   them at T-1's addresses in T-2's own universe, and Apply makes it so. */
void PatchInventoryDialog_Test::likeStructuresAreMatched()
{
    MonitorProperties *props = m_doc->monitorProperties();
    QList<quint32> ids;
    QHash<int, QList<Fixture *> > bars;
    QList<Truss *> trusses;
    for (int t = 0; t < 2; ++t)
    {
        Truss *truss = props->addTruss();
        truss->setName(QString("T-%1").arg(t + 1));
        trusses << truss;
        for (int b = 0; b < 2; ++b)
        {
            Fixture *f = new Fixture(m_doc);
            f->setChannels(90);
            f->setUniverse(quint32(5 + 2 * t));
            f->setAddress(quint32(b * 90 + t));      // T-2 one off
            f->setName(QString("T%1-B%2").arg(t + 1).arg(b + 1));
            QVERIFY(m_doc->addFixture(f));
            FixtureRigProps rp;
            rp.trussId = truss->id();
            rp.trussOffset = 0.5f + b;
            props->setFixtureRigProps(f->id(), rp);
            bars[t] << f;
            ids << f->id();
        }
    }
    PatchInventoryDialog dlg(m_doc, ids);
    QComboBox *pattern = dlg.findChild<QComboBox *>("matchPattern");
    QVERIFY2(pattern != nullptr, "fixtures on two structures should offer Match");
    QCOMPARE(pattern->count(), 2);
    const QString t1 = QString("truss:%1").arg(trusses.first()->id());
    QCOMPARE(dlg.matchStructures(t1), 2);
    dlg.accept();
    QCOMPARE(bars[1].at(0)->universe(), quint32(7));
    QCOMPARE(bars[1].at(0)->address(), quint32(0));
    QCOMPARE(bars[1].at(1)->address(), quint32(90));
    QCOMPARE(bars[0].at(1)->address(), quint32(90));  // the pattern stays put
}

QTEST_MAIN(PatchInventoryDialog_Test)

/*****************************************************************************
 * Re-addressing fixtures that are already patched
 *****************************************************************************/

// The dialog's column numbers, as the tests above spell them.
static const int COL_MODE = 2;
static const int COL_STATUS = 8;

static Fixture *patched(Doc *doc, int channels, quint32 uni, quint32 addr, const QString &name)
{
    Fixture *f = new Fixture(doc);
    f->setChannels(channels);
    f->setUniverse(uni);
    f->setAddress(addr);
    f->setName(name);
    doc->addFixture(f);
    return f;
}

void PatchInventoryDialog_Test::patchedFixturesStartWhereTheyAre()
{
    Fixture *b = patched(m_doc, 4, 0, 40, "B");
    Fixture *a = patched(m_doc, 4, 0, 20, "A");
    Fixture *s = staged(m_doc, 4, "S");
    PatchInventoryDialog dlg(m_doc, { b->id(), s->id(), a->id() });
    QCOMPARE(dlg.windowTitle(), QString("Patch / Re-address"));
    QCOMPARE(dlg.m_table->rowCount(), 3);
    const QList<PatchPlanner::Assignment> plan = dlg.currentPlan();
    // Patched ones first, in address order, where they are.
    QCOMPARE(plan[0].fixtureId, a->id());
    QCOMPARE(plan[0].address, quint32(20));
    QCOMPARE(plan[1].fixtureId, b->id());
    QCOMPARE(plan[2].fixtureId, s->id());
    QCOMPARE(dlg.m_table->item(0, COL_STATUS)->text(), QString("unchanged"));
    // Their mode can change here too ("change the mode to accommodate").
    QVERIFY(dlg.m_table->cellWidget(0, COL_MODE) != nullptr);
    // The staged one still has somewhere to go, so there is something to apply.
    QVERIFY(dlg.m_apply->isEnabled());

    PatchInventoryDialog onlyPatched(m_doc, { a->id(), b->id() });
    QVERIFY2(!onlyPatched.m_apply->isEnabled(), "nothing moves, nothing to apply");
}

void PatchInventoryDialog_Test::placeMovesTheSelectionAsABlock()
{
    Fixture *a = patched(m_doc, 4, 0, 20, "A");
    Fixture *b = patched(m_doc, 4, 0, 40, "B");
    Fixture *c = patched(m_doc, 4, 0, 60, "C");
    PatchInventoryDialog dlg(m_doc, { a->id(), b->id(), c->id() });

    // A and B (rows 0, 1) to universe 3, address 101, keeping their 20 apart.
    dlg.placeRows(2, 100, true, { 0, 1 });
    const QList<PatchPlanner::Assignment> plan = dlg.currentPlan();
    QCOMPARE(plan[0].universe, quint32(2));
    QCOMPARE(plan[0].address, quint32(100));
    QCOMPARE(plan[1].address, quint32(120));
    QCOMPARE(plan[2].universe, quint32(0));          // C was not selected
    QCOMPARE(plan[2].address, quint32(60));
    QVERIFY(dlg.m_table->item(0, COL_STATUS)->text().startsWith("moves from U1.021"));
    QVERIFY(dlg.m_apply->isEnabled());
}

void PatchInventoryDialog_Test::placePacksAroundTheOtherRows()
{
    Fixture *a = patched(m_doc, 4, 0, 20, "A");
    Fixture *b = patched(m_doc, 4, 0, 40, "B");
    Fixture *c = patched(m_doc, 4, 0, 60, "C");
    PatchInventoryDialog dlg(m_doc, { a->id(), b->id(), c->id() });

    // C first, by hand, to 1..4 -- then pack A and B from 1: they go round it,
    // not onto where C will be (nor treat C's old 61..64 as taken).
    dlg.placeRows(0, 0, false, { 2 });
    dlg.placeRows(0, 0, false, { 0, 1 });
    const QList<PatchPlanner::Assignment> plan = dlg.currentPlan();
    QCOMPARE(plan[2].address, quint32(0));
    QCOMPARE(plan[0].address, quint32(4));
    QCOMPARE(plan[1].address, quint32(8));
    QCOMPARE(dlg.m_summary->text().contains("0 conflict"), true);
}

void PatchInventoryDialog_Test::applyMovesABlockOntoItsOwnChannels()
{
    Fixture *a = patched(m_doc, 4, 0, 0, "A");
    Fixture *b = patched(m_doc, 4, 0, 4, "B");
    PatchInventoryDialog dlg(m_doc, { a->id(), b->id() });
    dlg.placeRows(0, 2, true);                       // up by two, onto themselves
    QVERIFY(dlg.m_apply->isEnabled());
    dlg.accept();
    QCOMPARE(dlg.result(), int(QDialog::Accepted));
    QCOMPARE(a->address(), quint32(2));
    QCOMPARE(b->address(), quint32(6));
    QCOMPARE(m_doc->fixtureForAddress(0), Fixture::invalidId());
}

void PatchInventoryDialog_Test::aClashSaysWhereItWantedToBe()
{
    Fixture *owner = patched(m_doc, 8, 1, 10, "Owner");
    Fixture *clash = staged(m_doc, 8, "Clash");
    clash->blockSignals(true);
    clash->setUniverse(1);
    clash->setAddress(12);
    clash->blockSignals(false);
    clash->setAddressClash(true);

    // Opened with no list: every unpatched fixture, the clash among them.
    PatchInventoryDialog dlg(m_doc);
    QCOMPARE(dlg.m_table->rowCount(), 1);
    const QString note = dlg.m_table->item(0, COL_STATUS)->text();
    QVERIFY2(note.contains("universe 2, address 13") && note.contains(owner->name()),
             qPrintable(note));
    dlg.accept();
    QVERIFY(clash->isPatched());
    QVERIFY(!clash->addressClash());
}

void PatchInventoryDialog_Test::placeCountingUpGivesEachTheNextUniverse()
{
    QList<Fixture *> lanterns;
    for (int i = 1; i <= 3; ++i)
    {
        lanterns << staged(m_doc, 15, QString("Lantern #%1").arg(i));
    }
    Fixture *busy = new Fixture(m_doc);                  // universe 7 is in use
    busy->setChannels(4);
    busy->setUniverse(6);
    QVERIFY(m_doc->addFixture(busy));

    PatchInventoryDialog dlg(m_doc);
    dlg.placeCountingUp(19, 0);                          // from universe 20, address 1
    QHash<quint32, quint32> uni;
    foreach (const PatchPlanner::Assignment &a, dlg.currentPlan())
        uni.insert(a.fixtureId, a.universe);
    QCOMPARE(uni.value(lanterns.at(0)->id()), quint32(19));
    QCOMPARE(uni.value(lanterns.at(1)->id()), quint32(20));
    QCOMPARE(uni.value(lanterns.at(2)->id()), quint32(21));
    QVERIFY(dlg.m_apply->isEnabled());

    // Counting up into a universe something else uses: said, not applied.
    dlg.placeCountingUp(4, 0);                           // 5, 6, 7 -- and 7 is busy
    bool conflict = false;
    for (int r = 0; r < dlg.m_table->rowCount(); ++r)
        conflict = conflict || dlg.m_table->item(r, 8)->text().contains("CONFLICT");
    QVERIFY(conflict);
    QVERIFY(!dlg.m_apply->isEnabled());

    // Back up clear and apply: patched where they were counted.
    dlg.placeCountingUp(19, 0);
    dlg.accept();
    QCOMPARE(lanterns.at(2)->universe(), quint32(21));
    QVERIFY(lanterns.at(2)->isPatched());
}

/* "when I tried to patch the rest of the lights on T1 to the t1-int universe
   .. it tried to create conflicts vs using what was available": two bars in
   it already, two more lights to come, one of them patched elsewhere. */
void PatchInventoryDialog_Test::fitKeepsWhatIsThereAndFillsTheGaps()
{
    Fixture *b1 = patched(m_doc, 90, 5, 0, "T1-B1");
    Fixture *b2 = patched(m_doc, 90, 5, 90, "T1-B2");
    Fixture *sw = patched(m_doc, 165, 0, 106, "T1-SW");
    Fixture *cw = staged(m_doc, 165, "T1-CW");
    m_doc->inputOutputMap()->addUniverse();          // enough universes for 5
    while (m_doc->inputOutputMap()->universesCount() < 7)
        m_doc->inputOutputMap()->addUniverse();
    PatchInventoryDialog dlg(m_doc, { b1->id(), b2->id(), sw->id(), cw->id() });

    QComboBox *how = dlg.findChild<QComboBox *>("placeHow");
    QVERIFY(how != nullptr);
    QCOMPARE(how->currentIndex(), 0);                // into the free space, by default
    QCOMPARE(dlg.fitRows(5, 0), 0);
    QHash<quint32, PatchPlanner::Assignment> at;
    foreach (const PatchPlanner::Assignment &a, dlg.currentPlan())
        at.insert(a.fixtureId, a);
    QCOMPARE(at[b1->id()].address, quint32(0));      // the bars stay put
    QCOMPARE(at[b2->id()].address, quint32(90));
    QCOMPARE(at[sw->id()].universe, quint32(5));     // the rest fill the gap
    QCOMPARE(at[cw->id()].universe, quint32(5));
    QList<quint32> starts = { at[sw->id()].address, at[cw->id()].address };
    std::sort(starts.begin(), starts.end());
    QCOMPARE(starts, QList<quint32>({ 180, 345 }));
    QVERIFY(dlg.findChild<QWidget *>("fitBar")->isHidden());
    QVERIFY2(dlg.m_apply->isEnabled(), "no conflicts: it can be applied");
    dlg.accept();
    QCOMPARE(sw->universe(), quint32(5));
    QCOMPARE(b1->address(), quint32(0));
}

/* "flag if it goes over 1 U .. tho I want the option to continue that patch" */
void PatchInventoryDialog_Test::whatHasNoRoomIsFlaggedAndCanCarryOn()
{
    patched(m_doc, 400, 1, 0, "Big");                // not in the dialog: stays
    Fixture *a = staged(m_doc, 60, "A");
    Fixture *b = staged(m_doc, 80, "B");
    while (m_doc->inputOutputMap()->universesCount() < 3)
        m_doc->inputOutputMap()->addUniverse();
    PatchInventoryDialog dlg(m_doc, { a->id(), b->id() });
    const QList<PatchPlanner::Assignment> before = dlg.currentPlan();

    QCOMPARE(dlg.fitRows(1, 0), 1);                  // 112 free: A fits, B doesn't
    QWidget *bar = dlg.findChild<QWidget *>("fitBar");
    QVERIFY(!bar->isHidden());
    QHash<quint32, PatchPlanner::Assignment> at;
    foreach (const PatchPlanner::Assignment &p, dlg.currentPlan())
        at.insert(p.fixtureId, p);
    QCOMPARE(at[a->id()].universe, quint32(1));
    QCOMPARE(at[a->id()].address, quint32(400));
    foreach (const PatchPlanner::Assignment &p, before)
        if (p.fixtureId == b->id())
        {
            QCOMPARE(at[b->id()].universe, p.universe);   // left where it was
            QCOMPARE(at[b->id()].address, p.address);
        }
    int row = -1;
    for (int r = 0; r < dlg.m_table->rowCount(); r++)
        if (dlg.m_table->item(r, 0)->data(Qt::UserRole).toUInt() == b->id())
            row = r;
    QVERIFY(dlg.m_table->item(row, COL_STATUS)->text().contains("no room"));

    dlg.findChild<QPushButton *>("fitCarryOn")->click();
    at.clear();
    foreach (const PatchPlanner::Assignment &p, dlg.currentPlan())
        at.insert(p.fixtureId, p);
    QCOMPARE(at[b->id()].universe, quint32(2));      // on into the next
    QCOMPARE(at[b->id()].address, quint32(0));
    QCOMPARE(at[a->id()].address, quint32(400));     // A stays
    QVERIFY(bar->isHidden());
}

/* "I want to be able to change the mode to accommodate where possible. That
   should update the fixture" */
void PatchInventoryDialog_Test::fitByChangingModesShrinksTheBiggestFirst()
{
    QLCFixtureMode *big1 = nullptr, *small1 = nullptr, *big2 = nullptr, *small2 = nullptr;
    Fixture *p = stagedTwoMode(m_doc, 200, 50, 1, &big1, &small1);   // Basic 200, Extended 50
    Fixture *q = stagedTwoMode(m_doc, 180, 40, 1, &big2, &small2);
    QVERIFY(p != nullptr && q != nullptr);
    QVERIFY(m_doc->patchFixtures({ { q->id(), 0, 300 } }));          // q already patched
    patched(m_doc, 200, 1, 0, "Taken");              // 312 free in universe 2
    while (m_doc->inputOutputMap()->universesCount() < 2)
        m_doc->inputOutputMap()->addUniverse();
    PatchInventoryDialog dlg(m_doc, { p->id(), q->id() });

    QCOMPARE(dlg.fitRows(1, 0), 1);                  // 200 + 180 > 312
    QCOMPARE(dlg.fitByChangingModes(), 0);           // the biggest (p) steps down: 50 + 180
    QHash<quint32, PatchPlanner::Assignment> at;
    foreach (const PatchPlanner::Assignment &a, dlg.currentPlan())
        at.insert(a.fixtureId, a);
    QCOMPARE(at[p->id()].mode, small1);
    QVERIFY(at[q->id()].mode == big2 || at[q->id()].mode == nullptr);
    QVERIFY(dlg.findChild<QWidget *>("fitBar")->isHidden());
    QVERIFY(dlg.m_apply->isEnabled());

    dlg.accept();                                    // the fixtures change
    QCOMPARE(p->fixtureMode(), small1);
    QCOMPARE(p->channels(), quint32(50));
    QCOMPARE(q->fixtureMode(), big2);
    QCOMPARE(q->universe(), quint32(1));

    // A patched fixture's mode is chosen here too, and applied.
    PatchInventoryDialog again(m_doc, { q->id() });
    QComboBox *cb = qobject_cast<QComboBox *>(again.m_table->cellWidget(0, COL_MODE));
    QVERIFY(cb != nullptr);
    cb->setCurrentIndex(cb->findText("Extended", Qt::MatchStartsWith));
    QCOMPARE(again.m_table->item(0, COL_STATUS)->text(), QString("mode changes"));
    QVERIFY(again.m_apply->isEnabled());
    again.accept();
    QCOMPARE(q->fixtureMode(), small2);
    QCOMPARE(q->channels(), quint32(40));
}

/* "still not patching the same all the time .. ordered by fixture name ..
   then the addressing should be in that order as well" */
void PatchInventoryDialog_Test::theSameGroupLandsTheSameWayInNameOrder()
{
    while (m_doc->inputOutputMap()->universesCount() < 3)
        m_doc->inputOutputMap()->addUniverse();
    // Scattered to start with: one in the target already, out of order.
    Fixture *sw = patched(m_doc, 30, 2, 0, "T1-SW");
    Fixture *b10 = patched(m_doc, 20, 2, 200, "T1-B10");
    Fixture *b2 = staged(m_doc, 20, "T1-B2");
    Fixture *cw = patched(m_doc, 30, 0, 50, "T1-CW");
    patched(m_doc, 10, 2, 100, "Other");             // not in the group: worked around

    auto run = [&]() {
        PatchInventoryDialog dlg(m_doc, { sw->id(), cw->id(), b10->id(), b2->id() });
        dlg.setAddressOrder(PatchPlanner::ByName);
        QStringList rows;
        for (int r = 0; r < dlg.m_table->rowCount(); r++)
            rows << dlg.m_table->item(r, 0)->text();
        QCOMPARE(rows, QStringList({ "T1-B2", "T1-B10", "T1-CW", "T1-SW" }));   // numbers as numbers
        QCOMPARE(dlg.fitRows(2, 0), 0);
        QHash<quint32, quint32> at;
        foreach (const PatchPlanner::Assignment &a, dlg.currentPlan())
            at.insert(a.fixtureId, a.address);
        QCOMPARE(at[b2->id()], quint32(0));          // in name order, around "Other" at 100
        QCOMPARE(at[b10->id()], quint32(20));
        QCOMPARE(at[cw->id()], quint32(40));
        QCOMPARE(at[sw->id()], quint32(70));
        dlg.accept();
    };
    run();
    // Shuffle them about and do it again: the same.
    QVERIFY(m_doc->patchFixtures({ { sw->id(), 2, 300 }, { cw->id(), 2, 400 }, { b2->id(), 1, 7 } }));
    run();
}

void PatchInventoryDialog_Test::moversFirstThenByKind()
{
    auto typed = [this](QLCFixtureDef::FixtureType type, const QString &name) {
        QLCFixtureDef *def = new QLCFixtureDef();
        def->setManufacturer("Test");
        def->setModel(name + " model");
        def->setType(type);
        QLCFixtureMode *mode = new QLCFixtureMode(def);
        mode->setName("Mode");
        QLCChannel *ch = new QLCChannel();
        ch->setName("Dimmer");
        def->addChannel(ch);
        mode->insertChannel(ch, 0);
        def->addMode(mode);
        Fixture *f = new Fixture(m_doc);
        f->setFixtureDefinition(def, mode);
        f->setName(name);
        f->setPatched(false);
        m_doc->addFixture(f);
        return f;
    };
    Fixture *wash = typed(QLCFixtureDef::ColorChanger, "A Wash");
    Fixture *bar = typed(QLCFixtureDef::LEDBarPixels, "B Bar");
    Fixture *spot = typed(QLCFixtureDef::MovingHead, "Z Spot");
    Fixture *beam = typed(QLCFixtureDef::MovingHead, "C Beam");
    PatchInventoryDialog dlg(m_doc, { wash->id(), bar->id(), spot->id(), beam->id() });
    dlg.setAddressOrder(PatchPlanner::ByKind);
    QStringList rows;
    for (int r = 0; r < dlg.m_table->rowCount(); r++)
        rows << dlg.m_table->item(r, 0)->text();
    QCOMPARE(rows, QStringList({ "C Beam", "Z Spot", "B Bar", "A Wash" }));
    QCOMPARE(dlg.fitRows(0, 0), 0);
    QHash<quint32, quint32> at;
    foreach (const PatchPlanner::Assignment &a, dlg.currentPlan())
        at.insert(a.fixtureId, a.address);
    QCOMPARE(at[beam->id()], quint32(0));
    QCOMPARE(at[spot->id()], quint32(1));
    QCOMPARE(at[bar->id()], quint32(2));
    QCOMPARE(at[wash->id()], quint32(3));
    dlg.setAddressOrder(PatchPlanner::ByName);       // back, for the next test's dialog
}

/* The changelog: "A clash check (overlaps, not ours, slots) runs before
   Apply now, on open and in the Patch dialog" -- with a venue applied
   whose house fixture clashes with a tour fixture, the dialog's summary
   line names the clash. */
void PatchInventoryDialog_Test::aVenueClashIsNamedInTheSummary()
{
    QTemporaryDir dir;
    VenueCorrections *v = m_doc->programmer()->venueCorrections();
    v->setShowFile(dir.filePath("Tour.qlcc"), false);
    Fixture *tour = new Fixture(m_doc);
    tour->setName("Tour 1");
    tour->setChannels(1);
    tour->setAddress(10);
    QVERIFY(m_doc->addFixture(tour));
    const QString lincoln = v->addVenue("Lincoln HS");
    QVERIFY(v->setActiveVenue(lincoln));
    Fixture *par = new Fixture(m_doc);
    par->setName("House par");
    par->setChannels(1);
    par->setAddress(50);
    QVERIFY(m_doc->addFixture(par));
    const quint32 parId = par->id();
    par->setOwner(RigOwner::House);
    QVERIFY(v->isVenueFixture(parId));
    QVERIFY(v->setActiveVenue(QString()));
    QVERIFY(m_doc->patchFixtures({ Doc::FixturePatch{ tour->id(), 0, 50 } }));
    QVERIFY(v->setActiveVenue(lincoln));        // applied anyway: the par unpatched
    QVERIFY(!v->clashes(lincoln).isEmpty());
    staged(m_doc, 8, "New");

    PatchInventoryDialog dlg(m_doc);
    const QString summary = dlg.m_summary->text();
    QVERIFY2(summary.contains("Lincoln HS clashes with the show: "), qPrintable(summary));
    QVERIFY2(summary.contains("House par"), qPrintable(summary));
    QVERIFY2(summary.contains("Tour 1"), qPrintable(summary));

    // No venue applied: no clash line.
    QVERIFY(v->setActiveVenue(QString()));
    PatchInventoryDialog off(m_doc);
    QVERIFY2(!off.m_summary->text().contains("clashes"), qPrintable(off.m_summary->text()));
}

void PatchInventoryDialog_Test::aConflictNamesWhatHoldsTheAddress()
{
    // His fountain: the flame's relay typed onto 28, which another holds.
    m_doc->inputOutputMap()->setUniverseName(2, "U03-WDMX");
    patched(m_doc, 2, 2, 27, "Fountain 24 relay");           // 28-29
    patched(m_doc, 1, 2, 29, "Fountain 24 flame");           // 30
    Fixture *flame = patched(m_doc, 1, 2, 99, "Fountain 25 flame");
    PatchInventoryDialog dlg(m_doc, { flame->id() });
    dlg.show();
    QVERIFY(!dlg.m_apply->isEnabled());
    QCOMPARE(dlg.m_whyNot->text(), QString("Apply is off: nothing has changed yet."));
    QVERIFY(!dlg.m_nextFree->isVisible());

    QSpinBox *addr = qobject_cast<QSpinBox *>(dlg.m_table->cellWidget(0, 6));
    addr->setValue(28);
    QCOMPARE(dlg.m_table->item(0, COL_STATUS)->text(), QString("CONFLICT: 28 is used by Fountain 24 relay"));
    QCOMPARE(dlg.m_whyNot->text(),
             QString("Apply is off. Fountain 25 flame in U03-WDMX: 28 is used by Fountain 24 relay."));
    QVERIFY(dlg.m_whyNot->isVisible() && dlg.m_nextFree->isVisible());
    QCOMPARE(dlg.m_nextFree->text(), QString("Use Next Free: 31"));
    const QString shotDir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!shotDir.isEmpty())
    {
        QTest::qWait(50);
        dlg.grab().save(shotDir + "/patch-conflict.png");
    }

    dlg.m_nextFree->click();
    QCOMPARE(addr->value(), 31);
    QVERIFY(dlg.m_apply->isEnabled());
    QVERIFY(dlg.m_whyNot->text().isEmpty());
    QVERIFY(!dlg.m_nextFree->isVisible());
    QVERIFY(flame->address() == 99);                         // not until Apply
    dlg.accept();
    QCOMPARE(flame->address(), quint32(30));
}

void PatchInventoryDialog_Test::aConflictWithTheVenueOrTheEndIsNamed()
{
    QTemporaryDir dir;
    VenueCorrections *v = m_doc->programmer()->venueCorrections();
    v->setShowFile(dir.filePath("Tour.qlcc"), false);
    const QString lincoln = v->addVenue("Lincoln HS");
    VenueRig::NotOurs keep;
    keep.universe = 0;
    keep.from = 0;
    keep.to = 49;
    v->setNotOurs(lincoln, { keep });
    QVERIFY(v->setActiveVenue(lincoln));
    Fixture *a = patched(m_doc, 8, 1, 0, "A");
    PatchInventoryDialog dlg(m_doc, { a->id() });
    dlg.show();
    qobject_cast<UniverseCombo *>(dlg.m_table->cellWidget(0, 5))->setUniverse(0);
    QCOMPARE(dlg.m_table->item(0, COL_STATUS)->text(),
             QString("CONFLICT: 1 is reserved by the venue Lincoln HS"));
    // Around the venue's channels too.
    QCOMPARE(dlg.m_nextFree->text(), QString("Use Next Free: 51"));

    // Past the end: said as such, and the next free is found from the top.
    qobject_cast<QSpinBox *>(dlg.m_table->cellWidget(0, 6))->setValue(508);
    QCOMPARE(dlg.m_table->item(0, COL_STATUS)->text(),
             QString("CONFLICT: runs past 512 (8 channels, so 505 at most)"));
    dlg.useNextFree();
    QCOMPARE(dlg.currentPlan().first().address, quint32(50));
    QVERIFY(dlg.m_apply->isEnabled());

    // A universe the venue keeps whole has no room at all.
    v->setNotOurs(lincoln, { VenueRig::NotOurs() });
    dlg.refreshConflicts();
    QVERIFY(!dlg.m_nextFree->isVisible());
    QVERIFY2(dlg.m_whyNot->text().contains("No room left"), qPrintable(dlg.m_whyNot->text()));
}

void PatchInventoryDialog_Test::nextFreeClearsEveryConflict()
{
    patched(m_doc, 10, 0, 0, "Show 1");                      // 1-10
    patched(m_doc, 2, 0, 12, "Show 2");                      // 13-14
    Fixture *a = patched(m_doc, 4, 1, 0, "A");
    Fixture *b = patched(m_doc, 4, 1, 10, "B");
    Fixture *c = patched(m_doc, 4, 1, 20, "C");
    PatchInventoryDialog dlg(m_doc, { a->id(), b->id(), c->id() });
    dlg.show();
    // A on Show 1, B on both, C on a row that is fine where it is.
    dlg.placeRows(0, 0, true, { 0 });
    dlg.placeRows(0, 9, true, { 1 });
    QVERIFY2(dlg.m_table->item(1, COL_STATUS)->text() == "CONFLICT: 10 is used by Show 1 (and 1 more)",
             qPrintable(dlg.m_table->item(1, COL_STATUS)->text()));
    QVERIFY2(dlg.m_whyNot->text().endsWith("1 is used by Show 1. 1 more in conflict."),
             qPrintable(dlg.m_whyNot->text()));
    QCOMPARE(dlg.m_nextFree->text(), QString("Use Next Free for 2"));
    dlg.m_nextFree->click();
    const QList<PatchPlanner::Assignment> plan = dlg.currentPlan();
    QCOMPARE(plan[0].address, quint32(14));                  // 11-12 is too narrow
    QCOMPARE(plan[1].address, quint32(18));                  // and not onto A
    QCOMPARE(plan[2].universe, quint32(1));
    QCOMPARE(plan[2].address, quint32(20));
    QVERIFY(dlg.m_apply->isEnabled());

    // Two rows on each other: the second is named, by the first.
    dlg.placeRows(1, 20, true, { 0 });
    QCOMPARE(dlg.m_table->item(2, COL_STATUS)->text(), QString("CONFLICT: 21 is used by A"));
}

void PatchInventoryDialog_Test::aRemovedFixturesAddressesAreFree()
{
    Fixture *fire = patched(m_doc, 3, 0, 24, "SL Fountain Fire");       // 25-27
    Fixture *flame = patched(m_doc, 1, 0, 30, "Fountain 26 flame");
    QVERIFY(!m_doc->canPatchFixtures({ Doc::FixturePatch{ flame->id(), 0, 24 } }));
    QVERIFY(m_doc->deleteFixture(fire->id()));
    PatchInventoryDialog dlg(m_doc, { flame->id() });
    qobject_cast<QSpinBox *>(dlg.m_table->cellWidget(0, 6))->setValue(25);
    QVERIFY(dlg.m_apply->isEnabled());
    QVERIFY(m_doc->patchFixtures({ Doc::FixturePatch{ flame->id(), 0, 24 } }));
    QCOMPARE(m_doc->fixtureForAddress(24), flame->id());
}

void PatchInventoryDialog_Test::okInFixturePropertiesTakesATypedAddress()
{
    patched(m_doc, 3, 0, 27, "SR Fountain Relay");                      // 28-30
    Fixture *flame = patched(m_doc, 1, 0, 30, "Fountain 26 flame");
    QWidget parent;
    Monitor *mon = new Monitor(&parent, m_doc);

    // Typed onto the relay, OK: still open, and says what is there. Then a
    // free one, OK, without leaving the box or pressing Enter.
    bool stayed = false, taken = false;
    QString said;
    QTimer::singleShot(0, [&]() {
        QWidget *dlg = modalOrFixtureEditor();
        QSpinBox *addr = dlg != nullptr ? dlg->findChild<QSpinBox *>("fixtureAddress") : nullptr;
        QDialogButtonBox *btns = dlg != nullptr ? dlg->findChild<QDialogButtonBox *>() : nullptr;
        QLineEdit *edit = addr != nullptr ? addr->findChild<QLineEdit *>() : nullptr;
        if (edit == nullptr || btns == nullptr)
        {
            if (dlg != nullptr)
                dlg->close();
            return;
        }
        edit->setText("28");
        btns->button(QDialogButtonBox::Ok)->click();
        stayed = dlg->isVisible();
        for (QLabel *l : dlg->findChildren<QLabel *>())
            if (l->text().startsWith("Not moved") && l->isVisible())
                said = l->text();
        edit->setText("25");
        btns->button(QDialogButtonBox::Ok)->click();
        taken = !dlg->isVisible();
        if (!taken)
            dlg->close();
    });
    mon->editFixtureProperties(flame->id());
    QVERIFY(stayed);
    QVERIFY2(said.contains("SR Fountain Relay"), qPrintable(said));
    QVERIFY(taken);
    QCOMPARE(flame->address(), quint32(24));
    delete mon;
}

void PatchInventoryDialog_Test::theModeColumnFitsItsLongestName()
{
    // A mode name like "Effect (15ch)" was cut to "Effect (15ch" by a narrow
    // column: the Mode and Universe columns are as wide as their combo boxes.
    QLCFixtureMode *basic = nullptr, *ext = nullptr;
    Fixture *f = stagedTwoMode(m_doc, 3, 15, 1, &basic, &ext);
    QVERIFY(f != nullptr);
    ext->setName(QStringLiteral("Effect with a long name (15ch)"));
    PatchInventoryDialog dlg(m_doc, { f->id() });
    dlg.resize(900, 400);
    dlg.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dlg));
    QApplication::processEvents();
    QComboBox *mode = qobject_cast<QComboBox *>(dlg.m_table->cellWidget(0, 2));
    QVERIFY(mode != nullptr);
    QVERIFY2(dlg.m_table->columnWidth(2) >= mode->sizeHint().width(),
             qPrintable(QStringLiteral("column %1 < combo %2").arg(dlg.m_table->columnWidth(2)).arg(mode->sizeHint().width())));
    QWidget *uni = dlg.m_table->cellWidget(0, 5);
    QVERIFY(uni != nullptr);
    QVERIFY(dlg.m_table->columnWidth(5) >= uni->sizeHint().width());
}

void PatchInventoryDialog_Test::theIntroIsWholeAtTheSmallestSize()
{
    // At the dialog's smallest size the intro's last line was half hidden:
    // the label must be as tall as its wrapped text.
    QLCFixtureMode *basic = nullptr, *ext = nullptr;
    Fixture *f = stagedTwoMode(m_doc, 3, 15, 1, &basic, &ext);
    QVERIFY(f != nullptr);
    PatchInventoryDialog dlg(m_doc, { f->id() });
    dlg.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dlg));
    dlg.resize(dlg.minimumSizeHint().expandedTo(QSize(1024, 640)));
    QApplication::processEvents();
    QLabel *intro = dlg.findChild<QLabel *>(QStringLiteral("patchIntro"));
    QVERIFY(intro != nullptr);
    QVERIFY2(intro->height() >= intro->heightForWidth(intro->width()),
             qPrintable(QStringLiteral("%1 < %2").arg(intro->height()).arg(intro->heightForWidth(intro->width()))));
}
