/*
  Q Light Controller Plus - Test Unit
  patchundo_test.cpp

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

#include <QSignalSpy>
#include <QtTest>

#include "../common/stdprelude.h"
#define private public
#define protected public

#include "iopluginstub.h"
#include "patchundo_test.h"
#include "inputoutputmap.h"
#include "patchundo.h"
#include "outputpatch.h"
#include "inputpatch.h"
#include "universe.h"
#include "qlcfile.h"
#include "doc.h"

#undef protected
#undef private

#define TESTPLUGINDIR "../iopluginstub"
#define ENGINEDIR "../../src"
#include "../common/resource_paths.h"

static QDir testPluginDir()
{
    QDir dir(TESTPLUGINDIR);
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtPlugin));
    return dir;
}

static QString stubName(Doc *doc)
{
    return doc->ioPluginCache()->plugins().at(0)->name();
}

void PatchUndo_Test::initTestCase()
{
    m_doc = NULL;
}

void PatchUndo_Test::cleanupTestCase()
{
}

/* A fresh Doc per test. Plugin parameters live in the PLUGIN, keyed by
   universe, not in the patch -- so a shared Doc carries one test's outputIP
   into the next one's universe 0 and the failure lands somewhere unrelated to
   the cause. Found the hard way: these tests passed individually and failed as
   a suite. */
void PatchUndo_Test::init()
{
    m_doc = new Doc(this);
    m_doc->ioPluginCache()->load(testPluginDir());
    QVERIFY(m_doc->ioPluginCache()->plugins().size() != 0);
}

void PatchUndo_Test::cleanup()
{
    delete m_doc;
    m_doc = NULL;
}

void PatchUndo_Test::nothingHeldInitially()
{
    InputOutputMap iom(m_doc, 4);
    QVERIFY(iom.patchUndo() != NULL);
    QVERIFY(iom.patchUndo()->canUndo() == false);
    QVERIFY(iom.patchUndo()->summary().isEmpty());
    // Undoing nothing is a no-op, not a crash and not a false success.
    QVERIFY(iom.patchUndo()->undo() == false);
}

void PatchUndo_Test::captureThenUndoRestoresTheOutputPatch()
{
    InputOutputMap iom(m_doc, 4);
    const QString stub = stubName(m_doc);

    QVERIFY(iom.setOutputPatch(0, stub, "", 1, false, 0) == true);
    QCOMPARE(iom.outputPatch(0, 0)->output(), quint32(1));

    iom.patchUndo()->capture(QList<quint32>() << 0, "retarget universe 1");
    QVERIFY(iom.patchUndo()->canUndo() == true);
    QCOMPARE(iom.patchUndo()->summary(), QString("retarget universe 1"));

    QVERIFY(iom.setOutputPatch(0, stub, "", 3, false, 0) == true);
    QCOMPARE(iom.outputPatch(0, 0)->output(), quint32(3));

    QVERIFY(iom.patchUndo()->undo() == true);
    QCOMPARE(iom.outputPatchesCount(0), 1);
    QCOMPARE(iom.outputPatch(0, 0)->output(), quint32(1));

    // One step: spending it leaves nothing held.
    QVERIFY(iom.patchUndo()->canUndo() == false);
}

void PatchUndo_Test::undoRestoresPluginParameters()
{
    InputOutputMap iom(m_doc, 4);
    const QString stub = stubName(m_doc);

    QVERIFY(iom.setOutputPatch(0, stub, "", 0, false, 0) == true);
    iom.outputPatch(0, 0)->setPluginParameter("outputIP", "172.18.2.10");
    iom.outputPatch(0, 0)->setPluginParameter("outputUni", 17);

    iom.patchUndo()->capture(QList<quint32>() << 0, "retarget");

    iom.outputPatch(0, 0)->setPluginParameter("outputIP", "10.0.0.9");
    iom.outputPatch(0, 0)->setPluginParameter("outputUni", 3);

    QVERIFY(iom.patchUndo()->undo() == true);

    // Where a patch points is the whole reason undo exists here; restoring the
    // plugin line without its parameters would put the patch back on the right
    // interface and the wrong node.
    const QMap<QString, QVariant> p = iom.outputPatch(0, 0)->getPluginParameters();
    QCOMPARE(p.value("outputIP").toString(), QString("172.18.2.10"));
    QCOMPARE(p.value("outputUni").toInt(), 17);
}

void PatchUndo_Test::undoClearsParametersTheChangeAdded()
{
    InputOutputMap iom(m_doc, 4);
    const QString stub = stubName(m_doc);

    QVERIFY(iom.setOutputPatch(0, stub, "", 0, false, 0) == true);
    // Captured with NO outputIP at all -- i.e. broadcasting.
    iom.patchUndo()->capture(QList<quint32>() << 0, "aim at a node");
    QVERIFY(iom.outputPatch(0, 0)->getPluginParameters().contains("outputIP") == false);

    iom.outputPatch(0, 0)->setPluginParameter("outputIP", "172.18.2.10");
    QVERIFY(iom.outputPatch(0, 0)->getPluginParameters().contains("outputIP"));

    QVERIFY(iom.patchUndo()->undo() == true);

    // Writing the captured map back only overwrites keys the capture held, so
    // a parameter the change ADDED would survive the undo and the patch would
    // stay unicast when it used to broadcast. Absent must restore as absent.
    QVERIFY(iom.outputPatch(0, 0)->getPluginParameters().contains("outputIP") == false);
}

void PatchUndo_Test::undoRemovesAnExtraOutputLeg()
{
    InputOutputMap iom(m_doc, 4);
    const QString stub = stubName(m_doc);

    QVERIFY(iom.setOutputPatch(0, stub, "", 0, false, 0) == true);
    iom.patchUndo()->capture(QList<quint32>() << 0, "add a second output");

    QVERIFY(iom.setOutputPatch(0, stub, "", 1, false, 1) == true);
    QCOMPARE(iom.outputPatchesCount(0), 2);

    QVERIFY(iom.patchUndo()->undo() == true);
    QCOMPARE(iom.outputPatchesCount(0), 1);
    QCOMPARE(iom.outputPatch(0, 0)->output(), quint32(0));
}

void PatchUndo_Test::undoRestoresARemovedOutputLeg()
{
    InputOutputMap iom(m_doc, 4);
    const QString stub = stubName(m_doc);

    QVERIFY(iom.setOutputPatch(0, stub, "", 0, false, 0) == true);
    QVERIFY(iom.setOutputPatch(0, stub, "", 2, false, 1) == true);
    iom.outputPatch(0, 1)->setPluginParameter("outputIP", "172.18.2.11");
    QCOMPARE(iom.outputPatchesCount(0), 2);

    iom.patchUndo()->capture(QList<quint32>() << 0, "unpatch one leg");

    // Drop the FIRST leg, so restoring has to rebuild the order rather than
    // just append: getting this wrong swaps which node each leg feeds.
    QVERIFY(iom.setOutputPatch(0, QString(), "", 0, false, 0) == true);
    QCOMPARE(iom.outputPatchesCount(0), 1);
    QCOMPARE(iom.outputPatch(0, 0)->output(), quint32(2));

    QVERIFY(iom.patchUndo()->undo() == true);
    QCOMPARE(iom.outputPatchesCount(0), 2);
    QCOMPARE(iom.outputPatch(0, 0)->output(), quint32(0));
    QCOMPARE(iom.outputPatch(0, 1)->output(), quint32(2));
    QCOMPARE(iom.outputPatch(0, 1)->getPluginParameters().value("outputIP").toString(),
             QString("172.18.2.11"));
}

void PatchUndo_Test::undoRestoresTheInputPatchAndProfile()
{
    InputOutputMap iom(m_doc, 4);
    const QString stub = stubName(m_doc);

    QVERIFY(iom.setInputPatch(0, stub, "", 2) == true);
    iom.inputPatch(0)->setPluginParameter("midichannel", 5);

    iom.patchUndo()->capture(QList<quint32>() << 0, "change input");

    QVERIFY(iom.setInputPatch(0, stub, "", 3) == true);
    QCOMPARE(iom.inputPatch(0)->input(), quint32(3));

    QVERIFY(iom.patchUndo()->undo() == true);
    QVERIFY(iom.inputPatch(0) != NULL);
    QCOMPARE(iom.inputPatch(0)->input(), quint32(2));
    QCOMPARE(iom.inputPatch(0)->getPluginParameters().value("midichannel").toInt(), 5);
}

void PatchUndo_Test::undoClearsAnInputPatchThatDidNotExist()
{
    InputOutputMap iom(m_doc, 4);
    const QString stub = stubName(m_doc);

    // Nothing patched at capture time.
    QVERIFY(iom.inputPatch(0) == NULL || iom.inputPatch(0)->plugin() == NULL);
    iom.patchUndo()->capture(QList<quint32>() << 0, "patch an input");

    QVERIFY(iom.setInputPatch(0, stub, "", 1) == true);
    QVERIFY(iom.inputPatch(0) != NULL);

    QVERIFY(iom.patchUndo()->undo() == true);

    // "There was no patch here" must restore as a CLEARED patch, not as a
    // patch to an empty plugin -- otherwise undoing a first-time patch leaves
    // a broken one behind instead of nothing.
    QVERIFY(iom.inputPatch(0) == NULL || iom.inputPatch(0)->plugin() == NULL);
}

void PatchUndo_Test::undoIsOneStepDeep()
{
    InputOutputMap iom(m_doc, 4);
    const QString stub = stubName(m_doc);

    QVERIFY(iom.setOutputPatch(0, stub, "", 0, false, 0) == true);
    iom.patchUndo()->capture(QList<quint32>() << 0, "first");
    QVERIFY(iom.setOutputPatch(0, stub, "", 1, false, 0) == true);

    // A second capture replaces the first: the older state is gone, not
    // stacked. Restoring a state two changes stale would look like it worked.
    iom.patchUndo()->capture(QList<quint32>() << 0, "second");
    QCOMPARE(iom.patchUndo()->summary(), QString("second"));
    QVERIFY(iom.setOutputPatch(0, stub, "", 2, false, 0) == true);

    QVERIFY(iom.patchUndo()->undo() == true);
    QCOMPARE(iom.outputPatch(0, 0)->output(), quint32(1));   // not 0
}

void PatchUndo_Test::undoSkipsUniversesThatWentAway()
{
    InputOutputMap iom(m_doc, 4);
    const QString stub = stubName(m_doc);

    QVERIFY(iom.setOutputPatch(0, stub, "", 1, false, 0) == true);
    QVERIFY(iom.setOutputPatch(3, stub, "", 1, false, 0) == true);
    iom.patchUndo()->capture(QList<quint32>() << 0 << 3, "bulk retarget");

    QVERIFY(iom.setOutputPatch(0, stub, "", 2, false, 0) == true);
    QVERIFY(iom.setOutputPatch(3, stub, "", 2, false, 0) == true);

    // The last universe is removed after the capture. Universe add/remove is
    // explicitly out of scope, so its entry is skipped -- but the rest of the
    // step must still restore rather than the whole undo failing.
    QVERIFY(iom.removeUniverse(3) == true);

    QVERIFY(iom.patchUndo()->undo() == true);
    QCOMPARE(iom.outputPatch(0, 0)->output(), quint32(1));
}

void PatchUndo_Test::captureIgnoresDuplicatesAndUnknownUniverses()
{
    InputOutputMap iom(m_doc, 4);

    iom.patchUndo()->capture(QList<quint32>() << 0 << 0 << 0, "dupes");
    QCOMPARE(iom.patchUndo()->m_held.count(), 1);

    // A universe that does not exist contributes nothing rather than a bogus
    // entry that would "restore" onto whatever later takes that id.
    iom.patchUndo()->capture(QList<quint32>() << 99, "ghost");
    QVERIFY(iom.patchUndo()->canUndo() == false);
}

void PatchUndo_Test::undoRestoresADeletedUniverseWithItsPatches()
{
    InputOutputMap iom(m_doc, 3);
    const QString stub = stubName(m_doc);

    QVERIFY(iom.setOutputPatch(2, stub, "", 1, false, 0) == true);
    iom.outputPatch(2, 0)->setPluginParameter("outputIP", "172.18.2.20");
    iom.setUniverseName(2, "FOH");

    iom.patchUndo()->captureUniverses("delete universe FOH");
    QVERIFY(iom.removeUniverse(2) == true);
    QCOMPARE(iom.universesCount(), quint32(2));

    QVERIFY(iom.patchUndo()->undo() == true);

    // Back under the SAME id, which is what makes it safe: fixtures reference
    // a universe by id and merely lose output while it is gone, so restoring
    // the id re-adopts them with nothing else to rebuild.
    QCOMPARE(iom.universesCount(), quint32(3));
    QVERIFY(iom.universe(2) != NULL);
    QCOMPARE(iom.universe(2)->name(), QString("FOH"));
    QCOMPARE(iom.outputPatchesCount(2), 1);
    QCOMPARE(iom.outputPatch(2, 0)->output(), quint32(1));
    QCOMPARE(iom.outputPatch(2, 0)->getPluginParameters().value("outputIP").toString(),
             QString("172.18.2.20"));
}

void PatchUndo_Test::undoRemovesAnAddedUniverse()
{
    InputOutputMap iom(m_doc, 2);

    iom.patchUndo()->captureUniverses("add a universe");
    QVERIFY(iom.addUniverse() == true);
    QCOMPARE(iom.universesCount(), quint32(3));

    QVERIFY(iom.patchUndo()->undo() == true);
    QCOMPARE(iom.universesCount(), quint32(2));
}

void PatchUndo_Test::undoRestoresNameAndPassthroughOnlyWithTheList()
{
    InputOutputMap iom(m_doc, 2);
    const QString stub = stubName(m_doc);
    QVERIFY(iom.setOutputPatch(0, stub, "", 0, false, 0) == true);
    iom.setUniverseName(0, "Original");

    // A patch-only capture never claimed to hold the name, so undoing a patch
    // change must not quietly revert a rename somebody made in between.
    iom.patchUndo()->capture(QList<quint32>() << 0, "retarget");
    iom.setUniverseName(0, "Renamed");
    QVERIFY(iom.patchUndo()->undo() == true);
    QCOMPARE(iom.universe(0)->name(), QString("Renamed"));

    // A list capture DOES hold it, because it describes the universes
    // themselves rather than just their wiring.
    iom.patchUndo()->captureUniverses("delete a universe");
    iom.setUniverseName(0, "Renamed again");
    iom.universe(0)->setPassthrough(true);
    QVERIFY(iom.patchUndo()->undo() == true);
    QCOMPARE(iom.universe(0)->name(), QString("Renamed"));
    QVERIFY(iom.universe(0)->passthrough() == false);
}

void PatchUndo_Test::captureUniversesCanRestoreToAnEmptyWorkspace()
{
    InputOutputMap iom(m_doc, 0);
    QCOMPARE(iom.universesCount(), quint32(0));

    // Undoing "add the first universe" has to be able to get back to none, so
    // an empty capture is still a valid state rather than nothing held.
    iom.patchUndo()->captureUniverses("add the first universe");
    QVERIFY(iom.patchUndo()->canUndo() == true);

    QVERIFY(iom.addUniverse() == true);
    QCOMPARE(iom.universesCount(), quint32(1));

    QVERIFY(iom.patchUndo()->undo() == true);
    QCOMPARE(iom.universesCount(), quint32(0));
}

void PatchUndo_Test::undoRestoresTheFeedbackPatch()
{
    InputOutputMap iom(m_doc, 4);
    const QString stub = stubName(m_doc);

    QVERIFY(iom.setOutputPatch(1, stub, "", 0, true, 0) == true);
    QVERIFY(iom.feedbackPatch(1) != NULL);
    iom.feedbackPatch(1)->setPluginParameter("feedbackIP", "172.18.2.20");

    iom.patchUndo()->capture(QList<quint32>() << 1 << 2, "move the feedback");

    QVERIFY(iom.setOutputPatch(1, stub, "", 1, true, 0) == true);
    iom.feedbackPatch(1)->setPluginParameter("feedbackIP", "10.0.0.9");
    QVERIFY(iom.setOutputPatch(2, stub, "", 2, true, 0) == true);     // none before

    QVERIFY(iom.patchUndo()->undo() == true);
    QVERIFY(iom.feedbackPatch(1) != NULL);
    QCOMPARE(iom.feedbackPatch(1)->output(), quint32(0));
    QCOMPARE(iom.feedbackPatch(1)->getPluginParameters().value("feedbackIP").toString(),
             QString("172.18.2.20"));
    QVERIFY(iom.feedbackPatch(2) == NULL || iom.feedbackPatch(2)->plugin() == NULL);
}

void PatchUndo_Test::undoRestoresAKeptOfflineOutput()
{
    InputOutputMap iom(m_doc, 2);
    Universe *uni = iom.universe(0);

    Universe::OfflinePatch room;
    room.plugin = "ArtNet";
    room.line = 0;
    room.params.insert("outputIP", "10.0.0.20");
    room.params.insert("outputUni", 3);
    uni->addOfflinePatch(room);

    iom.patchUndo()->capture(QList<quint32>() << 0, "re-patch");

    // The change drops it (a re-patch of the universe) and adds another.
    uni->clearOfflinePatches(Universe::OutputPatchTag);
    Universe::OfflinePatch other = room;
    other.params.insert("outputIP", "10.0.0.99");
    uni->addOfflinePatch(other);

    QVERIFY(iom.patchUndo()->undo());
    const QList<Universe::OfflinePatch> back = uni->offlinePatches();
    QCOMPARE(back.count(), 1);
    QCOMPARE(back.first().plugin, QString("ArtNet"));
    QCOMPARE(back.first().params.value("outputIP").toString(), QString("10.0.0.20"));
    QCOMPARE(back.first().params.value("outputUni").toInt(), 3);
}

static Universe::OfflinePatch keptXTouch(Universe::PatchTagType tag)
{
    Universe::OfflinePatch board;
    board.tag = tag;
    board.plugin = "MIDI";
    board.uid = "X-Touch INT";
    board.line = 2;
    if (tag == Universe::InputPatchTag)
        board.profile = "Behringer X-Touch (MC)";
    board.usbId = "1397:00b4";
    board.params.insert("mode", 1);
    return board;
}

static QList<Universe::OfflinePatch> keptOf(Universe *uni, Universe::PatchTagType tag)
{
    QList<Universe::OfflinePatch> out;
    foreach (const Universe::OfflinePatch &rec, uni->offlinePatches())
        if (rec.tag == tag)
            out << rec;
    return out;
}

void PatchUndo_Test::undoKeepsAnInputThatIsntPluggedIn()
{
    InputOutputMap iom(m_doc, 2);
    const QString stub = stubName(m_doc);
    Universe *uni = iom.universe(0);
    uni->addOfflinePatch(keptXTouch(Universe::InputPatchTag));

    // The change is to the output: the board has nothing to do with it.
    iom.patchUndo()->capture(QList<quint32>() << 0, "add an output");
    QVERIFY(iom.setOutputPatch(0, stub, "", 1, false, 0));
    QVERIFY(iom.patchUndo()->undo());

    const QList<Universe::OfflinePatch> kept = keptOf(uni, Universe::InputPatchTag);
    QCOMPARE(kept.count(), 1);
    QCOMPARE(kept.first().uid, QString("X-Touch INT"));
    QCOMPARE(kept.first().profile, QString("Behringer X-Touch (MC)"));
    QCOMPARE(kept.first().usbId, QString("1397:00b4"));
    QCOMPARE(kept.first().params.value("mode").toInt(), 1);
}

void PatchUndo_Test::undoPutsBackAnInputThatIsntPluggedIn()
{
    InputOutputMap iom(m_doc, 2);
    const QString stub = stubName(m_doc);
    Universe *uni = iom.universe(0);
    uni->addOfflinePatch(keptXTouch(Universe::InputPatchTag));

    // Another board picked for the universe: the kept one goes.
    iom.patchUndo()->capture(QList<quint32>() << 0, "another board");
    QVERIFY(iom.setInputPatch(0, stub, "", 1));
    uni->clearOfflinePatches(Universe::InputPatchTag);

    QVERIFY(iom.patchUndo()->undo());
    QVERIFY(iom.inputPatch(0) == NULL || iom.inputPatch(0)->plugin() == NULL);
    const QList<Universe::OfflinePatch> kept = keptOf(uni, Universe::InputPatchTag);
    QCOMPARE(kept.count(), 1);
    QCOMPARE(kept.first().uid, QString("X-Touch INT"));
    QCOMPARE(kept.first().profile, QString("Behringer X-Touch (MC)"));
}

void PatchUndo_Test::undoKeepsAFeedbackThatIsntPluggedIn()
{
    InputOutputMap iom(m_doc, 2);
    const QString stub = stubName(m_doc);
    Universe *uni = iom.universe(0);
    uni->addOfflinePatch(keptXTouch(Universe::FeedbackPatchTag));

    iom.patchUndo()->capture(QList<quint32>() << 0, "add an output");
    QVERIFY(iom.setOutputPatch(0, stub, "", 1, false, 0));
    uni->clearOfflinePatches(Universe::FeedbackPatchTag);
    QVERIFY(iom.patchUndo()->undo());

    const QList<Universe::OfflinePatch> kept = keptOf(uni, Universe::FeedbackPatchTag);
    QCOMPARE(kept.count(), 1);
    QCOMPARE(kept.first().uid, QString("X-Touch INT"));
}

void PatchUndo_Test::undoKeepsABoardUnpluggedSince()
{
    IOPluginStub *stub = static_cast<IOPluginStub *>(m_doc->ioPluginCache()->plugins().at(0));
    stub->m_lineNames = QStringList() << "X-Touch INT" << "Launchpad";
    InputOutputMap iom(m_doc, 2);
    QVERIFY(iom.setInputPatch(0, stub->name(), "", 0));
    QCOMPARE(iom.inputPatch(0)->inputName(), QString("X-Touch INT"));

    iom.patchUndo()->capture(QList<quint32>() << 0, "another board");
    QVERIFY(iom.setInputPatch(0, stub->name(), "", 1));
    stub->m_lineNames = QStringList() << "Launchpad";       // the X-Touch is out

    QVERIFY(iom.patchUndo()->undo());
    // Not on the Launchpad, which has its line number now.
    QVERIFY(iom.inputPatch(0) == NULL || iom.inputPatch(0)->plugin() == NULL);
    const QList<Universe::OfflinePatch> kept = keptOf(iom.universe(0), Universe::InputPatchTag);
    QCOMPARE(kept.count(), 1);
    QCOMPARE(kept.first().uid, QString("X-Touch INT"));
    stub->m_lineNames.clear();
}

void PatchUndo_Test::undoFindsTheLineByItsName()
{
    IOPluginStub *stub = static_cast<IOPluginStub *>(m_doc->ioPluginCache()->plugins().at(0));
    stub->m_lineNames = QStringList() << "Backstage" << "Balcony" << "Booth";
    InputOutputMap iom(m_doc, 2);
    QVERIFY(iom.setInputPatch(0, stub->name(), "", 1));
    QVERIFY(iom.setOutputPatch(1, stub->name(), "", 1, false, 0));

    iom.patchUndo()->capture(QList<quint32>() << 0 << 1, "both to the booth");
    QVERIFY(iom.setInputPatch(0, stub->name(), "", 2));
    QVERIFY(iom.setOutputPatch(1, stub->name(), "", 2, false, 0));
    stub->m_lineNames = QStringList() << "Balcony" << "Booth";      // Backstage is out

    QVERIFY(iom.patchUndo()->undo());
    QCOMPARE(iom.inputPatch(0)->input(), quint32(0));
    QCOMPARE(iom.inputPatch(0)->inputName(), QString("Balcony"));
    QCOMPARE(iom.outputPatch(1, 0)->output(), quint32(0));
    QCOMPARE(iom.outputPatch(1, 0)->outputName(), QString("Balcony"));
    stub->m_lineNames.clear();
}

void PatchUndo_Test::clearForgetsTheHeldStep()
{
    InputOutputMap iom(m_doc, 4);
    const QString stub = stubName(m_doc);

    QVERIFY(iom.setOutputPatch(0, stub, "", 0, false, 0) == true);
    iom.patchUndo()->capture(QList<quint32>() << 0, "something");
    QVERIFY(iom.patchUndo()->canUndo() == true);

    iom.patchUndo()->clear();
    QVERIFY(iom.patchUndo()->canUndo() == false);
    QVERIFY(iom.patchUndo()->summary().isEmpty());
}

void PatchUndo_Test::changedSignalTracksAvailability()
{
    InputOutputMap iom(m_doc, 4);
    const QString stub = stubName(m_doc);
    QVERIFY(iom.setOutputPatch(0, stub, "", 0, false, 0) == true);

    QSignalSpy spy(iom.patchUndo(), SIGNAL(changed()));

    iom.patchUndo()->capture(QList<quint32>() << 0, "a");
    QCOMPARE(spy.count(), 1);

    // Undo spends the step, so the menu has to be told to grey out again.
    iom.patchUndo()->undo();
    QCOMPARE(spy.count(), 2);
    QVERIFY(iom.patchUndo()->canUndo() == false);
}

QTEST_GUILESS_MAIN(PatchUndo_Test)
