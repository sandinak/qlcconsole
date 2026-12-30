/*
  Q Light Controller Plus
  subcuemigrate_test.cpp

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

#include <QRegularExpression>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QTemporaryDir>
#include <QFileInfo>
#include <QtTest>
#include <QFile>
#include <QDir>

#include "../common/stdprelude.h"
#define private public
#define protected public
#include "mastertimer.h"
#include "universe.h"
#undef protected
#undef private

#include "../common/savedby061.h"
#include "subcuemigrate_test.h"
#include "showtreecontroller.h"
#include "qlcfixturedefcache.h"
#include "functionparent.h"
#include "showembedding.h"
#include "inputoutputmap.h"
#include "resource_paths.h"
#include "chaseraction.h"
#include "showtreemodel.h"
#include "qlcfile.h"
#include "chaser.h"
#include "doc.h"

using namespace ShowTree;

void SubCueMigrate_Test::init()
{
    m_doc = new Doc(this);
    QDir dir(INTERNAL_FIXTUREDIR);
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtFixture));
    QVERIFY(m_doc->fixtureDefCache()->loadMap(dir));
}

void SubCueMigrate_Test::cleanup()
{
    for (Function *f : m_doc->functions())
        f->stop(FunctionParent::master());
    tick(5);
    delete m_doc;
    m_doc = nullptr;
}

/* As App::loadXML: the show's embedded copies first, then <Engine>. */
bool SubCueMigrate_Test::open(const QString &path)
{
    m_doc->clearContents();
    m_doc->setWorkspacePath(QFileInfo(path).absolutePath());
    if (!m_doc->showEmbedding()->readWorkspace(path))
        return false;
    m_doc->showEmbedding()->apply(QFileInfo(path).absolutePath());
    QXmlStreamReader *xml = QLCFile::getXMLReader(path);
    if (xml == nullptr)
        return false;
    while (!xml->atEnd())
        if (xml->readNext() == QXmlStreamReader::DTD)
            break;
    bool ok = false;
    if (xml->readNextStartElement())
        while (xml->readNextStartElement())
        {
            if (xml->name() == QLatin1String("Engine"))
                ok = m_doc->loadXML(*xml, false);
            else
                xml->skipCurrentElement();
        }
    const bool err = xml->hasError();
    QLCFile::releaseXMLReader(xml);
    return ok && !err;
}

void SubCueMigrate_Test::tick(int n)
{
    for (int i = 0; i < n; ++i)
    {
        m_doc->masterTimer()->timerTick();
        QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
        for (Universe *u : ua)
            u->processFaders();
        m_doc->inputOutputMap()->releaseUniverses(false);
    }
}

void SubCueMigrate_Test::go(Chaser *c)
{
    ChaserAction action;
    action.m_action = ChaserNextStep;
    action.m_stepIndex = -1;
    action.m_masterIntensity = 1.0;
    action.m_stepIntensity = 1.0;
    action.m_fadeMode = Chaser::FromFunction;
    c->setAction(action);
    if (!c->isRunning())
        c->start(m_doc->masterTimer(), FunctionParent::master());
}

namespace
{
/** The palettes a cue's first layer plays for @a key. */
QList<quint32> layerPalettes(const Cue *c, const QString &key)
{
    if (c == nullptr || c->layers.isEmpty())
        return QList<quint32>();
    const Look *l = c->layers.first().look(key);
    return l == nullptr ? QList<quint32>() : l->palettes;
}

QString noteText(const ShowTreeController *st, quint32 cueId)
{
    QStringList out;
    for (const Note &n : st->notesOfCue(cueId))
        out << n.text;
    return out.join(QStringLiteral(" | "));
}
}

void SubCueMigrate_Test::theOlderFixtureOpensAndPlaysAsBefore()
{
    const QString path = QStringLiteral(SUBCUEMIGRATE_FIXTURE);
    QVERIFY2(QFileInfo::exists(path), qPrintable(path));
    QTemporaryDir dir;
    const QString copy = dir.filePath(QStringLiteral("SubCues-0.6.qlcc"));
    QVERIFY(QFile::copy(path, copy));
    QVERIFY(open(copy));
    ShowTreeController *st = m_doc->showTree();
    QVERIFY(m_doc->isModified());               // what changed is the show's to save

    // Verse In (1.1.2): 1.1.2.1 only stood for its own look -- gone.
    const CueList *verseIn = st->cueList(st->subCueList(29));
    QVERIFY(verseIn != nullptr);
    QVERIFY(!verseIn->firstWithGo);
    QCOMPARE(verseIn->cues.count(), 1);
    QCOMPARE(verseIn->cues.first().id, 102u);
    QVERIFY(st->cue(101) == nullptr);
    QVERIFY2(noteText(st, 29).contains("only stood for 1.1.2's own look"), qPrintable(noteText(st, 29)));

    // Verse Point (1.1.5.5): its first has a hit of its own -- the old rule
    // kept, and said so.
    const CueList *point = st->cueList(st->subCueList(31));
    QVERIFY(point != nullptr);
    QVERIFY(point->firstWithGo);
    QCOMPARE(point->cues.count(), 2);
    QVERIFY(st->subCuesFirstWithGo(105));
    QVERIFY2(noteText(st, 31).startsWith("Older show: 1.1.5.5.S1 plays with GO"), qPrintable(noteText(st, 31)));
    QVERIFY2(noteText(st, 31).contains("hits of its own"), qPrintable(noteText(st, 31)));

    // Chorus In (1.2.3): Chorus Sting folded in -- its Full Red is the cue's
    // own look now; Sub GO starts at Chorus Lift, as before.
    const CueList *chorus = st->cueList(st->subCueList(32));
    QVERIFY(chorus != nullptr);
    QVERIFY(!chorus->firstWithGo);
    QCOMPARE(chorus->cues.count(), 2);
    QCOMPARE(chorus->cues.at(0).id, 42u);
    QCOMPARE(chorus->cues.at(1).id, 44u);
    QVERIFY(st->cue(39) == nullptr);
    QCOMPARE(layerPalettes(st->cue(32), QStringLiteral("Dimmer")), QList<quint32>({ 0 }));
    QCOMPARE(layerPalettes(st->cue(32), QStringLiteral("Colour")), QList<quint32>({ 10 }));
    QVERIFY2(noteText(st, 32).contains("1.2.3.S1 Chorus Sting played with GO"), qPrintable(noteText(st, 32)));

    // Each press plays the cue it did before 0.7.
    const CueList *songs = st->cueList(28);
    QVERIFY(songs != nullptr);
    Chaser *outer = qobject_cast<Chaser *>(m_doc->function(songs->chaser));
    QVERIFY(outer != nullptr);
    auto onStage = [&]() {
        return st->cueOfStep(28, outer->currentStepIndex(), outer->currentSubCueIndex());
    };
    go(outer);                                  // Verse In: its own look (the stand-in's)
    tick();
    QCOMPARE(onStage(), 29u);
    QVERIFY(outer->isOnCueOwnLook());
    outer->subGo();                             // Verse Hit, as Sub GO played it
    tick();
    QCOMPARE(onStage(), 102u);
    go(outer);                                  // Verse Lift
    tick();
    QCOMPARE(onStage(), 30u);
    go(outer);                                  // Verse Point: with Point Flash, as before
    tick();
    QCOMPARE(outer->currentSubCueIndex(), 0);
    QCOMPARE(onStage(), 105u);
    outer->subGo();                             // Point Out
    tick();
    QCOMPARE(onStage(), 107u);
    go(outer);                                  // Chorus In: what Chorus Sting lit
    tick();
    QCOMPARE(onStage(), 32u);
    QVERIFY(outer->isOnCueOwnLook());
    outer->subGo();                             // Chorus Lift
    tick();
    QCOMPARE(onStage(), 42u);
    outer->subGo();                             // Chorus Drop
    tick();
    QCOMPARE(onStage(), 44u);
    outer->subGo();                             // the end: Stop
    tick();
    QCOMPARE(onStage(), 44u);

    // Shown as 1.1.2.S1; saved with the plain numbers 0.6 and older shows have.
    QCOMPARE(outer->subCue(0, 0).count(QLatin1Char('S')), 1);
    QString saved;
    QXmlStreamWriter out(&saved);
    QVERIFY(m_doc->saveXML(&out));
    static const QRegularExpression numbered(QStringLiteral("<Step [^>]*\\bCue=\"([^\"]*)\""));
    int steps = 0;
    for (auto it = numbered.globalMatch(saved); it.hasNext(); ++steps)
    {
        const QString number = it.next().captured(1);
        QVERIFY2(number.isEmpty() || isCueNumber(number), qPrintable(number));
    }
    QVERIFY(steps > 0);

    // Opening wrote nothing: the file stays as it was until saved.
    QFile f(copy);
    QVERIFY(f.open(QIODevice::ReadOnly));
    QVERIFY(!f.readAll().contains(" Start=\""));   // the file as it was: nothing written (not AutoStart=)
}

void SubCueMigrate_Test::savedAgainBy061KeepsEverySubCue_data()
{
    QTest::addColumn<bool>("baked");        // a cue changed there: its chasers made again
    QTest::addColumn<bool>("marked");       // saved by an 0.7 that marks the list's name
    QTest::newRow("saved") << false << true;
    QTest::newRow("changed and saved") << true << true;
    QTest::newRow("saved, from an earlier 0.7") << false << false;
}

void SubCueMigrate_Test::savedAgainBy061KeepsEverySubCue()
{
    QFETCH(bool, baked);
    QFETCH(bool, marked);
    QVERIFY(open(QStringLiteral(SUBCUEMIGRATE_FIXTURE)));
    ShowTreeController *st = m_doc->showTree();
    // 0.7 as it leaves it: 1.1.2 with one sub-cue, 1.2.3 with two, each
    // played by Sub GO after the cue's own look; 1.1.5.5 on the old rule.
    const quint32 kVerseIn = 29, kPoint = 31, kChorus = 32;
    auto ids = [this](quint32 cue) {
        QList<quint32> out;
        const ShowTreeController *t = m_doc->showTree();
        if (const CueList *l = t->cueList(t->subCueList(cue)))
            for (const Cue &c : l->cues)
                out << c.id;
        return out;
    };
    const QList<quint32> verse = ids(kVerseIn), point = ids(kPoint), chorus = ids(kChorus);
    QCOMPARE(verse.count(), 1);
    QCOMPARE(point.count(), 2);
    QCOMPARE(chorus.count(), 2);
    const QList<quint32> colour = layerPalettes(st->cue(kChorus), QStringLiteral("Colour"));
    const int notes = st->allNotes().count();
    const QString name = st->cueList(st->subCueList(kChorus))->name;

    QString saved;
    QXmlStreamWriter out(&saved);
    QVERIFY(m_doc->saveXML(&out));
    QCOMPARE(saved.count(QStringLiteral("SubCueHead=\"1\"")), 2);
    QString old = savedBy061(saved, baked);
    QVERIFY(!old.contains("SubCueHead") && !old.contains("Start=\"Cue\""));
    if (!marked)
        old.remove(QStringLiteral(" (0.7)"));

    m_doc->clearContents();
    QXmlStreamReader in(old);
    QVERIFY(in.readNextStartElement());
    QVERIFY(m_doc->loadXML(in, false));
    st = m_doc->showTree();
    QCOMPARE(ids(kVerseIn), verse);
    QCOMPARE(ids(kChorus), chorus);
    QCOMPARE(ids(kPoint), point);
    QCOMPARE(layerPalettes(st->cue(kChorus), QStringLiteral("Colour")), colour);
    QVERIFY(!st->cueList(st->subCueList(kVerseIn))->firstWithGo);
    QVERIFY(!st->cueList(st->subCueList(kChorus))->firstWithGo);
    QVERIFY(st->cueList(st->subCueList(kPoint))->firstWithGo);
    QCOMPARE(st->cueList(st->subCueList(kChorus))->name, name);     // the mark is the file's only
    QCOMPARE(noteText(st, kVerseIn).count("Opened in 0.7"), 1);     // from the first time
    QVERIFY(st->allNotes().count() <= notes + 1);                   // the old rule's, said again

    // GO: the cue's own look; Sub GO: each sub-cue.
    Chaser *outer = qobject_cast<Chaser *>(m_doc->function(st->cueList(28)->chaser));
    QVERIFY(outer != nullptr);
    auto onStage = [&]() {
        return st->cueOfStep(28, outer->currentStepIndex(), outer->currentSubCueIndex());
    };
    go(outer);
    tick();
    QCOMPARE(onStage(), kVerseIn);
    QVERIFY(outer->isOnCueOwnLook());
    outer->subGo();
    tick();
    QCOMPARE(onStage(), verse.first());
    for (int i = 0; i < 3; ++i)
    {
        go(outer);
        tick();
    }
    QCOMPARE(onStage(), kChorus);
    QVERIFY(outer->isOnCueOwnLook());
    for (quint32 sub : chorus)
    {
        outer->subGo();
        tick();
        QCOMPARE(onStage(), sub);
    }
}

void SubCueMigrate_Test::theBenchShowPlaysTheSameAtEachGo()
{
    const QString show = qEnvironmentVariable("SUBCUES_SHOW");
    if (show.isEmpty() || !QFileInfo::exists(show))
        QSKIP("no SUBCUES_SHOW here");
    QTemporaryDir fresh;
    const QString copy = QDir(fresh.path()).filePath(QFileInfo(show).fileName());
    QVERIFY(QFile::copy(show, copy));
    QVERIFY(open(copy));
    ShowTreeController *st = m_doc->showTree();
    // Nothing of it was from before 0.7's sub-cues: no note, no old rule.
    for (const Note &n : st->allNotes())
        QVERIFY2(!n.text.startsWith("Opened in 0.7") && !n.text.startsWith("Older show:"), qPrintable(n.text));
    int lists = 0;
    for (const Production &p : st->productions())
        for (const CueList &l : p.lists)
        {
            QVERIFY(!l.firstWithGo);
            if (l.looks || l.isSubCues() || l.cues.isEmpty())
                continue;
            Chaser *outer = qobject_cast<Chaser *>(m_doc->function(l.chaser));
            if (outer == nullptr)
                continue;
            ++lists;
            // Every GO, in the list's (running) order: the cue it plays is
            // the cue of that step, and it plays its own Collection -- or,
            // with sub-cues, its own look first.
            const QList<int> order = st->playOrderOf(l.id);
            int played = 0;
            for (int i = 0; i < order.count(); ++i)
            {
                go(outer);
                tick(2);
                if (!outer->isRunning())
                    break;
                const int at = outer->currentStepIndex();
                QVERIFY(at >= 0);
                const quint32 cue = st->cueOfStep(l.id, at, outer->currentSubCueIndex());
                QVERIFY(cue != invalidId());
                QCOMPARE(outer->currentSubCueIndex(), -1);
                const Cue *c = st->cue(cue);
                QVERIFY(c != nullptr);
                if (st->subCueList(cue) == invalidId())
                    QCOMPARE(outer->steps().at(at).fid, c->collection);
                else
                    QVERIFY(outer->isOnCueOwnLook());
                ++played;
            }
            QVERIFY(played > 0);
            outer->stop(FunctionParent::master());
            tick(2);
        }
    QVERIFY(lists > 0);
}

QTEST_MAIN(SubCueMigrate_Test)
