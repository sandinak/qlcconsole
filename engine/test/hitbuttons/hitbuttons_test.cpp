/*
  Q Light Controller Plus - Unit test
  hitbuttons_test.cpp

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

#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QSignalSpy>
#include <QBuffer>
#include <QtTest>

#include "hitbuttons_test.h"
#include "hitbuttons.h"
#include "showtreecontroller.h"
#include "doc.h"

using HB = HitButtons;
using Scope = ShowTree::HitScope;

namespace
{
const QString kXTouch = QStringLiteral("Behringer X-Touch");
const QString kMaize = QStringLiteral("MaizeDMX Playback Controller");
const QString kPmj = QStringLiteral("PMJ Black 1");

QByteArray saved(const HB *hits)
{
    QByteArray xml;
    QBuffer buffer(&xml);
    buffer.open(QIODevice::WriteOnly);
    QXmlStreamWriter w(&buffer);
    hits->saveXML(&w);
    return xml;
}

void load(HB *hits, const QByteArray &xml)
{
    QXmlStreamReader r(xml);
    r.readNextStartElement();
    hits->loadXML(r);
}
}

void HitButtons_Test::init()
{
    m_doc = new Doc(this);
}

void HitButtons_Test::cleanup()
{
    delete m_doc;
    m_doc = nullptr;
}

void HitButtons_Test::theDefaults()
{
    const HB *hits = m_doc->hitButtons();
    QVERIFY(hits != nullptr);
    QCOMPARE(HB::boards().first(), HB::padBoard());
    const QList<GamepadRole::Role> cue = { GamepadRole::A, GamepadRole::B, GamepadRole::X, GamepadRole::Y };
    const QList<GamepadRole::Role> show = { GamepadRole::DpadUp, GamepadRole::DpadRight, GamepadRole::DpadDown,
                                            GamepadRole::DpadLeft };
    for (int i = 0; i < 4; ++i)
    {
        QCOMPARE(hits->padJob(cue.at(i)), HB::cueHit(i + 1));
        QCOMPARE(hits->padJob(show.at(i)), HB::showHit(i + 1));
        QCOMPARE(hits->job(kXTouch, quint32(212 + i)), HB::cueHit(i + 1));
    }
    QCOMPARE(hits->job(kMaize, 128), HB::cueHit(1));
    QCOMPARE(hits->job(kMaize, 137), HB::cueHit(10));
    QCOMPARE(hits->job(kMaize, 143), HB::showHit(1));
    // The PMJ's Down row, on GO's own row: H1 to H10. Its Up row keeps its reset.
    for (int n = 1; n <= 10; ++n)
    {
        QCOMPARE(hits->job(kPmj, quint32(32896 + n)), HB::cueHit(n));
        QCOMPARE(hits->job(kPmj, quint32(32907 + n)), int(HB::Nothing));
    }
    QCOMPARE(hits->job(kPmj, 32896), int(HB::Nothing));     // GO
    // Not a hit button at all.
    QCOMPARE(hits->job(kXTouch, 222), int(HB::Nothing));
    QCOMPARE(hits->padJob(GamepadRole::Start), int(HB::Nothing));
    // One button for each job of a board, and each has a word for its label.
    for (const QString &board : HB::boards())
    {
        QList<int> seen;
        for (const HB::Button &b : HB::buttons())
            if (b.board == board)
            {
                QVERIFY2(!seen.contains(b.job), qPrintable(board + QLatin1Char(' ') + b.name));
                seen << b.job;
                QVERIFY(!HB::shortText(b.job).isEmpty() && !b.name.isEmpty());
                QCOMPARE(hits->buttonFor(board, b.job)->control, b.control);
            }
    }
    QCOMPARE(HB::shortText(HB::cueHit(3)), QStringLiteral("H3"));
    QCOMPARE(HB::shortText(HB::showHit(2)), QStringLiteral("Show 2"));
    QVERIFY(HB::shortText(HB::Nothing).isEmpty());
}

void HitButtons_Test::theShowSavesWhatItChanged()
{
    HB *hits = m_doc->hitButtons();
    // The defaults: nothing in the file, so a show opens the same everywhere.
    QVERIFY(saved(hits).isEmpty());
    m_doc->resetModified();
    QSignalSpy changed(hits, &HB::changed);
    HB::Changes c;
    c.insert({ kXTouch, 212 }, HB::cueHit(4));
    c.insert({ kXTouch, 215 }, HB::Nothing);
    c.insert({ kXTouch, 213 }, HB::cueHit(2));          // its default: no change
    c.insert({ QStringLiteral("A Newer Board"), 9 }, HB::showHit(7));
    hits->setChanges(c, { kMaize, HB::padBoard() });
    QCOMPARE(changed.count(), 1);
    QVERIFY(m_doc->isModified());
    QCOMPARE(hits->changes().count(), 3);
    QCOMPARE(hits->busking(), QStringList{ kMaize });     // the game controller never is
    QCOMPARE(hits->liveJob(kMaize, 128), int(HB::Nothing));
    QCOMPARE(hits->job(kMaize, 128), HB::cueHit(1));      // still set, for when it is back
    QCOMPARE(hits->liveJob(kXTouch, 212), HB::cueHit(4));
    // Set to the same: no change, the show not touched.
    hits->setChanges(c, { kMaize });
    QCOMPARE(changed.count(), 1);

    const QByteArray xml = saved(hits);
    Doc other(nullptr);
    load(other.hitButtons(), xml);
    QCOMPARE(other.hitButtons()->changes(), hits->changes());
    QCOMPARE(other.hitButtons()->busking(), hits->busking());
    QVERIFY(!other.isModified());
    QCOMPARE(saved(other.hitButtons()), xml);
    // A new show: the defaults again.
    other.clearContents();
    QVERIFY(saved(other.hitButtons()).isEmpty());
}

void HitButtons_Test::aHitMovesToAnotherKey()
{
    HB *hits = m_doc->hitButtons();
    QCOMPARE(hits->controls(kXTouch), QList<quint32>({ 212, 213, 214, 215 }));
    hits->setJob(kXTouch, 189, HB::cueHit(1));
    QCOMPARE(hits->job(kXTouch, 189), HB::cueHit(1));
    QCOMPARE(hits->job(kXTouch, 212), int(HB::Nothing));
    QCOMPARE(hits->controls(kXTouch), QList<quint32>({ 213, 214, 215, 189 }));
    hits->setJob(kMaize, 128, HB::Nothing);
    QVERIFY(!hits->isDefault(kXTouch));
    QVERIFY(!hits->isDefault(kMaize));
    // Back by hand is no change kept, nor is no hit on a key that never had one.
    hits->setJob(kXTouch, 212, HB::cueHit(1));
    QVERIFY(hits->isDefault(kXTouch));
    hits->setJob(kXTouch, 189, HB::showHit(1));
    hits->backToDefault(kXTouch);
    QVERIFY(hits->isDefault(kXTouch));
    QVERIFY(!hits->isDefault(kMaize));                    // the other board is left alone
}

void HitButtons_Test::aDamagedEntryIsSkipped()
{
    HB *hits = m_doc->hitButtons();
    load(hits, "<HitButtons>"
               "<Button Board=\"Behringer X-Touch\" Control=\"212\" Does=\"H11\"/>"
               "<Button Board=\"Behringer X-Touch\" Control=\"x\" Does=\"H2\"/>"
               "<Button Board=\"Behringer X-Touch\" Control=\"213\" Does=\"Dance\"/>"
               "<Button Control=\"214\" Does=\"H1\"/>"
               "<Lamp Colour=\"red\"><Deep/></Lamp>"
               "<Board Name=\"Game Controller\" For=\"Busking\"/>"
               "<Board Name=\"Behringer X-Touch\" For=\"Something New\"/>"
               "<Button Board=\"Behringer X-Touch\" Control=\"215\" Does=\"Show 3\"/>"
               "</HitButtons>");
    QCOMPARE(hits->changes().count(), 1);
    QCOMPARE(hits->job(kXTouch, 215), HB::showHit(3));
    QCOMPARE(hits->job(kXTouch, 212), HB::cueHit(1));
    QVERIFY(hits->busking().isEmpty());
}

void HitButtons_Test::aShowHitKeepsItsButton()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction(QStringLiteral("Show"));
    const quint32 one = st->addCueList(prod, QStringLiteral("Act 1"));
    const quint32 two = st->addCueList(prod, QStringLiteral("Act 2"));
    const quint32 a = st->addHit(Scope::Production, prod, QStringLiteral("A"));
    const quint32 b = st->addHit(Scope::Production, prod, QStringLiteral("B"));
    const quint32 c = st->addHit(Scope::Global, ShowTree::invalidId(), QStringLiteral("C"));
    QCOMPARE(st->hitButtonJob(a), HB::showHit(1));
    QCOMPARE(st->hitButtonJob(b), HB::showHit(2));
    QCOMPARE(st->hitButtonJob(c), HB::showHit(3));
    // Two lists' own hits are never live together: they share a button.
    const quint32 d = st->addHit(Scope::List, one, QStringLiteral("D"));
    const quint32 e = st->addHit(Scope::List, two, QStringLiteral("E"));
    QCOMPARE(st->hitButtonJob(d), HB::showHit(4));
    QCOMPARE(st->hitButtonJob(e), HB::showHit(4));
    // One deleted: no other moves, and the next new one takes its place.
    QVERIFY(st->removeCue(a));
    QCOMPARE(st->hitButtonJob(b), HB::showHit(2));
    QCOMPARE(st->hitButtonJob(c), HB::showHit(3));
    QCOMPARE(st->hitButtonJob(d), HB::showHit(4));
    const quint32 f = st->addHit(Scope::Production, prod, QStringLiteral("F"));
    QCOMPARE(st->hitButtonJob(f), HB::showHit(1));
    // Moved to where its button is taken: it takes a free one, the other stays.
    QVERIFY(st->setHitScope({ e }, Scope::List, one));
    QCOMPARE(st->hitButtonJob(d), HB::showHit(4));
    QCOMPARE(st->hitButtonJob(e), HB::showHit(5));
    // A cue's own hit goes by its H number instead.
    const quint32 cue = st->addCue(one, -1, QStringLiteral("Open"));
    QVERIFY(st->setHitScope({ e }, Scope::Cue, cue));
    QCOMPARE(st->hitButtonJob(e), HB::cueHit(1));
}

void HitButtons_Test::theButtonIsInTheFile()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction(QStringLiteral("Show"));
    const quint32 a = st->addHit(Scope::Production, prod, QStringLiteral("A"));
    const quint32 b = st->addHit(Scope::Production, prod, QStringLiteral("B"));
    QVERIFY(st->removeCue(a));
    m_doc->hitButtons()->setBusking(kXTouch, true);
    QByteArray xml;
    {
        QBuffer buffer(&xml);
        buffer.open(QIODevice::WriteOnly);
        QXmlStreamWriter w(&buffer);
        QVERIFY(m_doc->saveXML(&w));
    }
    Doc other(nullptr);
    QXmlStreamReader r(xml);
    QVERIFY(r.readNextStartElement());
    QVERIFY(other.loadXML(r));
    QCOMPARE(other.showTree()->hitButtonJob(b), HB::showHit(2));
    QVERIFY(other.hitButtons()->isBusking(kXTouch));
}

void HitButtons_Test::aButtonNeverPlaysAnotherHit()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction(QStringLiteral("Show"));
    const quint32 list = st->addCueList(prod, QStringLiteral("Act 1"));
    const quint32 open = st->addCue(list, -1, QStringLiteral("Open"));
    const quint32 dark = st->addCue(list, 0, QStringLiteral("Dark"));
    const quint32 h1 = st->addHit(Scope::Cue, open, QStringLiteral("One"));
    const quint32 h2 = st->addHit(Scope::Cue, open, QStringLiteral("Two"));
    const quint32 ours = st->addHit(Scope::Production, prod, QStringLiteral("Ours"));
    st->pickCue(open);
    QCOMPARE(st->hitOnButton(HB::cueHit(1)), h1);
    QCOMPARE(st->hitOnButton(HB::cueHit(2)), h2);
    QCOMPARE(st->hitOnButton(HB::cueHit(3)), ShowTree::invalidId());
    QCOMPARE(st->hitOnButton(HB::showHit(1)), ours);
    QCOMPARE(st->hitOnButton(HB::Nothing), ShowTree::invalidId());
    // H1 deleted: H1's button plays nothing, H2 stays on its own.
    QVERIFY(st->removeCue(h1));
    QCOMPARE(st->hitOnButton(HB::cueHit(1)), ShowTree::invalidId());
    QCOMPARE(st->hitOnButton(HB::cueHit(2)), h2);
    // A cue with no hits: not the last cue's, but the show's still.
    st->pickCue(dark);
    QCOMPARE(st->hitOnButton(HB::cueHit(2)), ShowTree::invalidId());
    QCOMPARE(st->hitOnButton(HB::showHit(1)), ours);
}

QTEST_GUILESS_MAIN(HitButtons_Test)
