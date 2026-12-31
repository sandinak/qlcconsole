/*
  Q Light Controller Plus
  showtreesections_test.cpp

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
#include <QRegularExpression>
#include <QBuffer>
#include <QtTest>

#include "showtreecontroller.h"
#include "showtreecommand.h"
#include "crewcalls.h"
#include "showtreemodel.h"
#include "fixturegroup.h"
#include "qlcpalette.h"
#include "fixture.h"
#include "chaser.h"
#include "doc.h"

#include "showtreesections_test.h"

using namespace ShowTree;

/* Song sections (Q190): one cue list per show, its songs sections of it,
   derived from the show's numbering scheme; Merge lists into one… for a show
   built as a list per song. */

namespace
{
Look look(const QString &key, quint32 palette)
{
    Look l;
    l.key = key;
    l.palettes << palette;
    return l;
}

Layer layer(quint32 id, quint32 group, QList<Look> looks)
{
    Layer l;
    l.id = id;
    l.target.groups << group;
    l.looks = looks;
    return l;
}

Cue cue(quint32 id, const QString &number, QList<Layer> layers = {}, CueMode mode = CueMode::ListDefault)
{
    Cue c;
    c.id = id;
    c.number = number;
    c.layers = layers;
    c.mode = mode;
    return c;
}

CueList listOf(quint32 id, const QString &name, const QStringList &numbers, quint32 firstCue)
{
    CueList l;
    l.id = id;
    l.name = name;
    l.mode = ListMode::Tracking;
    for (int i = 0; i < numbers.count(); ++i)
        l.cues << cue(firstCue + quint32(i), numbers.at(i));
    return l;
}

QStringList numbersOf(const CueList &l)
{
    QStringList out;
    for (int i = 0; i < l.cues.count(); ++i)
        out << cueNumberAt(l, i);
    return out;
}

QStringList titles(const QList<Section> &sections)
{
    QStringList out;
    for (const Section &s : sections)
        out << QStringLiteral("%1[%2-%3]").arg(sectionTitle(s)).arg(s.first).arg(s.last);
    return out;
}

QByteArray productionXml(const Production &p)
{
    QByteArray xml;
    QBuffer buffer(&xml);
    buffer.open(QIODevice::WriteOnly);
    QXmlStreamWriter w(&buffer);
    saveXML(&w, p);
    return xml;
}

/** ...without the ids of what is baked, which a delete undone makes again. */
QByteArray showXml(const Production &p)
{
    QString xml = QString::fromUtf8(productionXml(p));
    static const QRegularExpression baked(QStringLiteral(" (Collection|Chaser)=\"\\d+\""));
    return xml.remove(baked).toUtf8();
}

Target groupTarget(quint32 g)
{
    Target t;
    t.groups << g;
    return t;
}

// Groups and palettes of the model-only tests: just ids.
enum : quint32 { Front = 1, Back = 2, Blue = 50, Red = 51, Half = 60, Full = 61 };
} // namespace

void ShowTreeSections_Test::init()
{
    m_doc = new Doc(this);
    m_fixtures.clear();
    for (int i = 0; i < 4; ++i)
    {
        Fixture *fxi = new Fixture(m_doc);
        fxi->setName(QString("Dim %1").arg(i + 1));
        fxi->setAddress(quint32(i));
        fxi->setUniverse(0);
        fxi->setChannels(1);
        m_doc->addFixture(fxi);
        m_fixtures << fxi->id();
    }
}

void ShowTreeSections_Test::cleanup()
{
    delete m_doc;
    m_doc = nullptr;
}

/****************************************************************************
 * The scheme
 ****************************************************************************/

void ShowTreeSections_Test::schemeKeysForEachPreset()
{
    // {S}.{P}.{II}: the first level, whatever its size (period-separated).
    QCOMPARE(sectionKey(Numbering::ShowPartIteration, "0.0.1"), QString("0"));
    QCOMPARE(sectionKey(Numbering::ShowPartIteration, "1.0.1"), QString("1"));
    QCOMPARE(sectionKey(Numbering::ShowPartIteration, "12.10.2.5"), QString("12"));
    QCOMPARE(sectionKey(Numbering::ShowPartIteration, "3"), QString("3"));
    // Eos / MA: the hundred.
    QCOMPARE(sectionKey(Numbering::Hundreds, "100"), QString("100"));
    QCOMPARE(sectionKey(Numbering::Hundreds, "199.5"), QString("100"));
    QCOMPARE(sectionKey(Numbering::Hundreds, "215"), QString("200"));
    QCOMPARE(sectionKey(Numbering::Hundreds, "57"), QString("0"));
    // QLab (by hand) and None: the number says nothing.
    QCOMPARE(sectionKey(Numbering::Manual, "1.0.1"), QString());
    QCOMPARE(sectionKey(Numbering::None, "1.0.1"), QString());
    QCOMPARE(sectionKey(Numbering::ShowPartIteration, "intro"), QString());
    // Saved by name; an unknown one (an older or newer build's) is None.
    for (Numbering n : { Numbering::None, Numbering::ShowPartIteration, Numbering::Hundreds, Numbering::Manual })
        QCOMPARE(stringToNumbering(numberingToString(n)), n);
    QCOMPARE(stringToNumbering("Bogus"), Numbering::None);
}

void ShowTreeSections_Test::sectionsGroupByTheScheme()
{
    CueList l = listOf(1, "Show", { "0.0.1", "0.0.2", "0.0.3", "1.0.1", "1.1.1", "1.1.2", "2.0.1" }, 10);
    SectionHead h;
    h.key = "1";
    h.name = "Everybody Scream";
    l.sections << h;

    QCOMPARE(titles(sectionsOf(l, Numbering::ShowPartIteration)),
             QStringList({ "0[0-2]", "1 — Everybody Scream[3-5]", "2[6-6]" }));
    const QList<Section> s = sectionsOf(l, Numbering::ShowPartIteration);
    QCOMPARE(s.at(1).headCue, quint32(13));
    QCOMPARE(sectionOfIndex(s, 4), 1);
    QCOMPARE(sectionOfIndex(s, 9), -1);
    // None: no sections; a Looks section and sub-cues never have them.
    QVERIFY(sectionsOf(l, Numbering::None).isEmpty());
    CueList looks = l;
    looks.looks = true;
    QVERIFY(sectionsOf(looks, Numbering::ShowPartIteration).isEmpty());

    // Hundreds per song.
    const CueList eos = listOf(2, "Eos", { "1", "50", "100", "101.5", "150", "200", "201" }, 20);
    QCOMPARE(titles(sectionsOf(eos, Numbering::Hundreds)),
             QStringList({ "0[0-1]", "100[2-4]", "200[5-6]" }));
}

void ShowTreeSections_Test::manualSectionsBeginAtTheirCues()
{
    CueList l = listOf(1, "QLab", { "1", "2", "3", "4", "5" }, 10);
    SectionHead a;
    a.cue = 11;
    a.name = "Opener";
    SectionHead b;
    b.cue = 13;
    l.sections << b << a;   // in any order
    // Cue 1 is in none; Opener 2..3; an unnamed one 4..5.
    QCOMPARE(titles(sectionsOf(l, Numbering::Manual)), QStringList({ "Opener[1-2]", "Section[3-4]" }));
    // The same heads mean nothing under a scheme (sections follow numbers).
    QCOMPARE(titles(sectionsOf(l, Numbering::ShowPartIteration)),
             QStringList({ "1[0-0]", "2[1-1]", "3[2-2]", "4[3-3]", "5[4-4]" }));
}

void ShowTreeSections_Test::aSchemeIsSuggestedFromTheNumbers()
{
    Production p;
    p.lists << listOf(1, "Show", { "0.0.1", "0.0.2", "1.0.1", "1.1.1" }, 10);
    QCOMPARE(suggestNumbering(p), Numbering::ShowPartIteration);
    Production eos;
    eos.lists << listOf(1, "Show", { "100", "101", "101.5", "200", "201" }, 10);
    QCOMPARE(suggestNumbering(eos), Numbering::Hundreds);
    // One hundred only, or plain 1, 2, 3: nothing to suggest.
    Production one;
    one.lists << listOf(1, "Show", { "100", "101", "102" }, 10);
    QCOMPARE(suggestNumbering(one), Numbering::None);
    Production plain;
    plain.lists << listOf(1, "Show", { "1", "2", "3", "4" }, 10);
    QCOMPARE(suggestNumbering(plain), Numbering::None);
    QCOMPARE(suggestNumbering(Production()), Numbering::None);
}

void ShowTreeSections_Test::aCueAddedInASectionStaysInIt()
{
    const CueList l = listOf(1, "Show", { "0.0.1", "1.0.1", "1.0.3", "2.0.1" }, 10);
    const Numbering spi = Numbering::ShowPartIteration;
    // At the end of song 1: the next iteration, not song 2's.
    QCOMPARE(numberInSection(l, spi, 2, "1"), QString("1.0.4"));
    QCOMPARE(numberForInsertIn(l, spi, 2), QString("1.0.4"));
    // At the top of song 2: before 2.0.1, still song 2.
    QCOMPARE(numberInSection(l, spi, 2, "2"), QString("2"));
    // A new section after the last: {S}.0.1, music starts.
    QString key, number;
    QVERIFY(nextSection(l, spi, &key, &number));
    QCOMPARE(key, QString("3"));
    QCOMPARE(number, QString("3.0.1"));
    // An empty list starts at 0 (setup, preshow).
    QVERIFY(nextSection(CueList(), spi, &key, &number));
    QCOMPARE(number, QString("0.0.1"));
    // One level only: "1" .. "3" in section 1 is a point cue, not 2.
    const CueList flat = listOf(2, "Flat", { "1", "3" }, 20);
    QCOMPARE(numberForInsert(flat, 0), QString("2"));
    QCOMPARE(numberForInsertIn(flat, spi, 0), QString("1.5"));
    // Hundreds: after 199, before 200 -> 199.5; the next song 300.
    const CueList eos = listOf(3, "Eos", { "100", "199", "200" }, 30);
    QCOMPARE(numberForInsertIn(eos, Numbering::Hundreds, 1), QString("199.5"));
    QVERIFY(nextSection(eos, Numbering::Hundreds, &key, &number));
    QCOMPARE(number, QString("300"));
    // No scheme: as before.
    QCOMPARE(numberForInsertIn(flat, Numbering::None, 0), QString("2"));
    QVERIFY(!nextSection(l, Numbering::Manual, &key, &number));
}

/****************************************************************************
 * Merge lists into one
 ****************************************************************************/

/* Three lists, one per song: tracking, tracking, non-tracking. Merged, the
   cues are in order with their numbers, each later list's start is Block,
   and every cue puts on stage what it did. */
void ShowTreeSections_Test::mergeKeepsOrderNumbersAndTracking()
{
    Production p;
    p.id = 100;
    p.name = "Dance Hysteria";
    CueList pre = listOf(1, "Preshow", {}, 0);
    pre.cues << cue(10, "0.0.1", { layer(101, Front, { look(KeyDimmer, Half) }) })
             << cue(11, "0.0.2", { layer(111, Back, { look(KeyColour, Blue) }) });
    CueList song = listOf(2, "Everybody Scream", {}, 0);
    song.cues << cue(20, "1.0.1", { layer(201, Back, { look(KeyDimmer, Full) }) })
              << cue(21, "1.1.1", { layer(211, Front, { look(KeyColour, Red) }) });
    CueList end = listOf(3, "End", {}, 0);
    end.mode = ListMode::NonTracking;
    end.cues << cue(30, "2.0.1", { layer(301, Front, { look(KeyDimmer, Full) }) })
             << cue(31, "2.0.2", { layer(311, Back, { look(KeyDimmer, Half) }) });
    p.lists << pre << song << end;
    p.mainList = 2;

    QHash<quint32, Stage> before;
    for (const CueList &l : p.lists)
        for (const ResolvedCue &rc : resolve(l))
            before.insert(rc.cueId, stageOf(rc));

    MergeReport report;
    QString why;
    QVERIFY2(mergeLists(p, { 1, 2, 3 }, &report, &why), qPrintable(why));
    QCOMPARE(p.lists.count(), 1);
    const CueList &m = p.lists.first();
    QCOMPARE(m.id, quint32(1));
    QCOMPARE(m.name, QString("Dance Hysteria"));
    QCOMPARE(p.mainList, quint32(1));
    QCOMPARE(numbersOf(m), QStringList({ "0.0.1", "0.0.2", "1.0.1", "1.1.1", "2.0.1", "2.0.2" }));
    QList<quint32> ids;
    for (const Cue &c : m.cues)
        ids << c.id;
    QCOMPARE(ids, QList<quint32>({ 10, 11, 20, 21, 30, 31 }));
    QVERIFY(report.renumbered.isEmpty());
    QVERIFY2(report.notes.isEmpty(), qPrintable(report.notes.join("; ")));
    // Block at each former list start; the non-tracking list's cues keep
    // playing Block in a tracking list.
    QCOMPARE(m.cues.at(2).mode, CueMode::Block);
    QCOMPARE(m.cues.at(3).mode, CueMode::ListDefault);
    QCOMPARE(m.cues.at(4).mode, CueMode::Block);
    QCOMPARE(m.cues.at(5).mode, CueMode::Block);
    QCOMPARE(report.blocked, QList<quint32>({ 20 }));     // 30 was Block already
    // Tracking: every cue plays as it did.
    for (const ResolvedCue &rc : resolve(m))
        QVERIFY2(stageOf(rc) == before.value(rc.cueId), qPrintable(QString::number(rc.cueId)));
    // The scheme the numbers show, and a section per list named after it.
    QCOMPARE(p.numbering, Numbering::ShowPartIteration);
    QCOMPARE(titles(sectionsOf(m, p.numbering)),
             QStringList({ "0 — Preshow[0-1]", "1 — Everybody Scream[2-3]", "2 — End[4-5]" }));

    // Refused: one list, a list twice, a Looks section.
    Production q;
    q.lists << listOf(1, "A", { "1" }, 10) << listOf(2, "B", { "2" }, 20);
    QVERIFY(!mergeLists(q, { 1 }, nullptr, &why));
    QVERIFY(!mergeLists(q, { 1, 1 }, nullptr, &why));
    q.lists[1].looks = true;
    QVERIFY(!mergeLists(q, { 1, 2 }, nullptr, &why));
    QCOMPARE(q.lists.count(), 2);
}

/* Two songs both numbered from 1: the second's clashing numbers change
   (and are said), the rest keep theirs; the order is the lists'. With
   numbers that say nothing, the sections are made by hand (Manual). */
void ShowTreeSections_Test::mergeRenumbersOnlyOnAClash()
{
    Production p;
    p.lists << listOf(1, "Opener", { "1", "2", "3" }, 10) << listOf(2, "Closer", { "3", "7", "8" }, 20);
    MergeReport report;
    QVERIFY(mergeLists(p, { 1, 2 }, &report));
    const CueList &m = p.lists.first();
    QCOMPARE(m.cues.count(), 6);
    QCOMPARE(m.cues.at(3).id, quint32(20));
    const QStringList numbers = numbersOf(m);
    QCOMPARE(numbers.mid(0, 3), QStringList({ "1", "2", "3" }));
    QVERIFY(numbers.at(3) != "3");
    QVERIFY(compareCueNumbers(numbers.at(3), "3") > 0 && compareCueNumbers(numbers.at(3), "7") < 0);
    QCOMPARE(numbers.mid(4), QStringList({ "7", "8" }));
    QCOMPARE(report.renumbered, QStringList({ QString("Closer 3 → %1").arg(numbers.at(3)) }));
    QCOMPARE(p.numbering, Numbering::Manual);
    QCOMPARE(titles(sectionsOf(m, p.numbering)), QStringList({ "Opener[0-2]", "Closer[3-5]" }));

    // A cue numbered as another's sub-cue clashes too (show control would
    // fire the cue for the sub-cue).
    Production s;
    s.lists << listOf(1, "A", { "1", "2" }, 10) << listOf(2, "B", { "2.1", "5" }, 20);
    CueList subs;
    subs.id = 9;
    subs.subOf = 11;
    subs.cues << cue(90, "1");
    s.lists << subs;
    QVERIFY(mergeLists(s, { 1, 2 }, &report));
    QCOMPARE(report.renumbered.count(), 1);
    QVERIFY(numbersOf(s.lists.first()).at(2) != "2.1");
}

/* A list starting with a Cue-only cue: it played from nothing and passed
   nothing on, so the cue after it started from nothing too. Both start
   from nothing in the merged list. */
void ShowTreeSections_Test::mergeKeepsACueOnlyStart()
{
    Production p;
    CueList a = listOf(1, "A", {}, 0);
    a.cues << cue(10, "1", { layer(101, Front, { look(KeyDimmer, Full) }) });
    CueList b = listOf(2, "B", {}, 0);
    b.cues << cue(20, "2", { layer(201, Back, { look(KeyDimmer, Full) }) }, CueMode::CueOnly)
           << cue(21, "3", { layer(211, Back, { look(KeyColour, Blue) }) })
           << cue(22, "4", { layer(221, Front, { look(KeyColour, Red) }) });
    p.lists << a << b;
    QHash<quint32, Stage> before;
    for (const CueList &l : p.lists)
        for (const ResolvedCue &rc : resolve(l))
            before.insert(rc.cueId, stageOf(rc));
    MergeReport report;
    QVERIFY(mergeLists(p, { 1, 2 }, &report));
    QCOMPARE(report.blocked, QList<quint32>({ 20, 21 }));
    for (const ResolvedCue &rc : resolve(p.lists.first()))
        QVERIFY2(stageOf(rc) == before.value(rc.cueId), qPrintable(QString::number(rc.cueId)));
    QVERIFY(report.notes.isEmpty());
}

/****************************************************************************
 * The controller
 ****************************************************************************/

void ShowTreeSections_Test::controllerSongsByDefault()
{
    ShowTreeController *st = m_doc->showTree();
    // What a person makes (+ Production, `production "x"`) is songs by default.
    const quint32 prod = st->addProduction("Show", Numbering::ShowPartIteration);
    const quint32 list = st->addCueList(prod, "Show");
    QCOMPARE(st->numbering(prod), Numbering::ShowPartIteration);

    // The first cue of an empty list is 0.0.1, so the first song is 1.x.x, not 2.
    const quint32 c = st->addCue(list, -1, "Setup");
    QCOMPARE(st->cue(c)->number, QString("0.0.1"));
    const quint32 song = st->addSection(list, "Opener");
    QCOMPARE(st->cue(song)->number, QString("1.0.1"));
    QCOMPARE(st->cue(st->addSection(list, "Second"))->number, QString("2.0.1"));

    // A show saved with no scheme: + Section sets one in the same undo step.
    const quint32 old = st->addProduction("Old");
    const quint32 oldList = st->addCueList(old, "Old");
    QCOMPARE(st->numbering(old), Numbering::None);
    const quint32 head = st->addSection(oldList, "Song");
    QVERIFY(head != invalidId());
    QCOMPARE(st->numbering(old), Numbering::ShowPartIteration);
    QVERIFY(st->undo());
    QCOMPARE(st->numbering(old), Numbering::None);
    QVERIFY(st->cueList(oldList)->cues.isEmpty());
}

void ShowTreeSections_Test::controllerSectionsAndBlock()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Show");
    const quint32 list = st->addCueList(prod, "Show");
    QVERIFY(st->sections(list).isEmpty());
    QVERIFY(st->setNumbering(prod, Numbering::ShowPartIteration));
    QVERIFY(!st->setNumbering(prod, Numbering::ShowPartIteration));     // no change, no step
    QCOMPARE(st->numbering(prod), Numbering::ShowPartIteration);

    // + Section: 0.0.1 (setup), then 1.0.1.
    const quint32 setup = st->addSection(list, "Preshow");
    QCOMPARE(st->cue(setup)->number, QString("0.0.1"));
    QVERIFY(st->renameNode(setup, "Setup"));
    const quint32 song = st->addSection(list, "Everybody Scream");
    QCOMPARE(st->cue(song)->number, QString("1.0.1"));
    QVERIFY(st->renameNode(song, "Music starts"));
    // + Cue after the preshow's last cue stays in the preshow.
    const quint32 announcer = st->addCue(list, 0, "Announcer");
    QCOMPARE(st->cue(announcer)->number, QString("0.0.2"));
    QList<Section> s = st->sections(list);
    QCOMPARE(titles(s), QStringList({ "0 — Preshow[0-1]", "1 — Everybody Scream[2-2]" }));
    // A cue at the top of the song.
    const quint32 top = st->addCueInSection(list, s.at(1), "Count-in");
    QCOMPARE(st->cue(top)->number, QString("1"));
    Section in;
    QVERIFY(st->sectionOfCue(top, &in));
    QCOMPARE(in.key, QString("1"));

    // Rename; empty takes the name away.
    s = st->sections(list);
    QVERIFY(st->setSectionName(list, s.at(1), "Everybody Scream (encore)"));
    QCOMPARE(sectionTitle(st->sections(list).at(1)), QString("1 — Everybody Scream (encore)"));
    QVERIFY(st->setSectionName(list, st->sections(list).at(1), ""));
    QCOMPARE(sectionTitle(st->sections(list).at(1)), QString("1"));
    QVERIFY(st->undo());
    QCOMPARE(sectionTitle(st->sections(list).at(1)), QString("1 — Everybody Scream (encore)"));

    // Block at section start: the section's first cue.
    s = st->sections(list);
    QVERIFY(!st->sectionBlocks(list, s.at(1)));
    QVERIFY(st->setSectionBlock(list, s.at(1), true));
    QCOMPARE(st->cue(top)->mode, CueMode::Block);
    QVERIFY(st->sectionBlocks(list, s.at(1)));
    QVERIFY(st->setSectionBlock(list, s.at(1), false));
    QCOMPARE(st->cue(top)->mode, CueMode::ListDefault);

    // By hand (QLab): a section begins at a cue; removing it joins it up.
    QVERIFY(st->setNumbering(prod, Numbering::Manual));
    QVERIFY(st->sections(list).isEmpty());
    QCOMPARE(st->addSection(list, "Song", song), song);
    QCOMPARE(titles(st->sections(list)), QStringList({ "Song[3-3]" }));
    const QList<Section> manual = st->sections(list);
    const quint32 first = st->addCueInSection(list, manual.first(), "Intro");
    QCOMPARE(st->sections(list).first().headCue, first);
    QVERIFY(st->removeSection(list, first));
    QVERIFY(st->sections(list).isEmpty());
}

namespace
{
QStringList numbersIn(ShowTreeController *st, quint32 listId)
{
    QStringList out;
    const CueList *l = st->cueList(listId);
    for (int i = 0; i < l->cues.count(); ++i)
        out << st->cueNumber(*l, i);
    return out;
}

/** A cue at the end of @a listId numbered @a number. */
quint32 cueAtEnd(ShowTreeController *st, quint32 listId, const QString &number, const QString &name)
{
    const quint32 id = st->addCue(listId, int(st->cueList(listId)->cues.count()) - 1, name);
    Cue c = *st->cue(id);
    c.number = number;
    if (!st->setCue(c))
        return invalidId();
    return id;
}

Section songOf(ShowTreeController *st, quint32 listId, const QString &key)
{
    for (const Section &s : st->sections(listId))
        if (s.key == key)
            return s;
    return Section();
}
}

/* Renumber Song… (2026-11-12): after sub-cues are made main cues (or cues
   added between) a song's numbers are untidy; it numbers each part's cues
   1, 2, 3… keeping the song and the part, in one undo step. */
void ShowTreeSections_Test::renumberSongTidiesEachPart()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Show");
    const quint32 list = st->addCueList(prod, "Show");
    QVERIFY(st->setNumbering(prod, Numbering::ShowPartIteration));
    const quint32 setup = cueAtEnd(st, list, "0.0.1", "Setup");
    const quint32 countIn = cueAtEnd(st, list, "1", "Count-in");
    const quint32 intro = cueAtEnd(st, list, "1.0.2", "Intro");
    const quint32 verse = cueAtEnd(st, list, "1.0.5", "Verse");
    const quint32 chorus = cueAtEnd(st, list, "1.0.6", "Chorus");
    const quint32 fog = cueAtEnd(st, list, "1.0.6.5", "Fog");
    const quint32 bridge = cueAtEnd(st, list, "1.2.3", "Bridge");
    const quint32 out = cueAtEnd(st, list, "1.2.8", "Out");
    const quint32 next = cueAtEnd(st, list, "2.0.4", "Next song");
    for (quint32 id : { setup, countIn, intro, verse, chorus, fog, bridge, out, next })
        QVERIFY(id != invalidId());
    const quint32 hit = st->addSubCue(bridge, "Hit");       // stays a sub-cue: follows its cue

    // Two sub-cues of the verse made main cues: point numbers, 1.0.6 taken.
    const quint32 v1 = st->addSubCue(verse, "Verse a");
    const quint32 v2 = st->addSubCue(verse, "Verse b");
    QString msg;
    QVERIFY2(st->makeInlineCues({ v1, v2 }, &msg), qPrintable(msg));
    const QStringList untidy = numbersIn(st, list);
    QCOMPARE(untidy.count(), 11);
    QCOMPARE(untidy.at(4).count('.'), 3);                   // 1.0.5.x
    QCOMPARE(untidy.at(5).count('.'), 3);
    const QString undoBefore = st->undoText();

    // Point cues kept under their cue: the plan only.
    const Section song = songOf(st, list, "1");
    QCOMPARE(song.headCue, countIn);
    QString why;
    QList<ShowTreeController::Renumbered> plan = st->renumberSongPlan(list, song, 1, 1, false, &why);
    QVERIFY2(!plan.isEmpty(), qPrintable(why));
    QStringList to;
    for (const ShowTreeController::Renumbered &r : plan)
        to << r.to;
    QCOMPARE(to, QStringList({ "1.0.1", "1.0.2", QString(untidy.at(4)).replace("1.0.5.", "1.0.2."),
                               QString(untidy.at(5)).replace("1.0.5.", "1.0.2."), "1.0.3", "1.0.3.5",
                               "1.2.1", "1.2.1.S1", "1.2.2" }));
    QCOMPARE(numbersIn(st, list), untidy);                  // a plan changes nothing

    // Whole numbers: each part 1, 2, 3…; the count-in, the setup and the
    // next song stay; the sub-cue follows its cue.
    plan = st->renumberSongPlan(list, song, 1, 1, true, &why);
    QCOMPARE(plan.count(), 9);
    QCOMPARE(plan.at(7).cue, hit);
    QCOMPARE(plan.at(7).from, QString("1.2.3.S1"));
    QCOMPARE(plan.at(7).to, QString("1.2.1.S1"));
    QVERIFY(st->renumberSong(list, song));
    QCOMPARE(numbersIn(st, list), QStringList({ "0.0.1", "1", "1.0.1", "1.0.2", "1.0.3", "1.0.4", "1.0.5", "1.0.6",
                                                "1.2.1", "1.2.2", "2.0.4" }));
    QCOMPARE(st->cueNumber(*st->cueList(st->subCueList(bridge)), 0), QString("1.2.1.S1"));
    QCOMPARE(st->cue(fog)->number, QString("1.0.6"));
    QCOMPARE(st->undoText(), QString("Renumber song"));
    // The songs are as they were: none changed song.
    QCOMPARE(titles(st->sections(list)), QStringList({ "0[0-0]", "1[1-9]", "2[10-10]" }));
    // The chaser plays the new numbers.
    const Chaser *chaser = qobject_cast<const Chaser *>(m_doc->function(st->cueList(list)->chaser));
    QVERIFY(chaser != nullptr);
    QCOMPARE(chaser->stepCue(9), QString("1.2.2"));

    // Again: nothing to do, said.
    QVERIFY(!st->renumberSong(list, songOf(st, list, "1"), 1, 1, true, &why));
    QCOMPARE(why, QString("This song is numbered so already."));
    // In tens, found by its first cue.
    QVERIFY(st->renumberSong(list, song, 10, 10));
    QCOMPARE(numbersIn(st, list).mid(2, 8), QStringList({ "1.0.10", "1.0.20", "1.0.30", "1.0.40", "1.0.50",
                                                          "1.0.60", "1.2.10", "1.2.20" }));

    // One undo step each.
    QVERIFY(st->undo());
    QCOMPARE(numbersIn(st, list).at(9), QString("1.2.2"));
    QVERIFY(st->undo());
    QCOMPARE(numbersIn(st, list), untidy);
    QCOMPARE(st->undoText(), undoBefore);
    QVERIFY(st->redo());
    QCOMPARE(numbersIn(st, list).at(9), QString("1.2.2"));

    // Manual numbering: the numbers say nothing about a song.
    QVERIFY(st->setNumbering(prod, Numbering::Manual));
    QVERIFY(!st->renumberSong(list, song, 1, 1, true, &why));
    QVERIFY2(why.contains("Manual"), qPrintable(why));
}

/* Hundreds (Eos / MA): a song's cues whole numbers in its hundred; one that
   would run into the next song is refused. */
void ShowTreeSections_Test::renumberSongUnderHundreds()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Show");
    const quint32 list = st->addCueList(prod, "Show");
    QVERIFY(st->setNumbering(prod, Numbering::Hundreds));
    for (const char *n : { "100", "120", "120.5", "140", "200" })
        QVERIFY(cueAtEnd(st, list, n, n) != invalidId());
    const Section song = songOf(st, list, "100");
    QVERIFY(st->renumberSong(list, song, 0, 1));
    QCOMPARE(numbersIn(st, list), QStringList({ "100", "101", "102", "103", "200" }));
    QVERIFY(st->undo());

    // Into 200's hundred: refused, nothing changed, no undo step.
    const QString undo = st->undoText();
    QString why;
    QVERIFY(st->renumberSongPlan(list, song, 0, 40, true, &why).isEmpty());
    QVERIFY2(why.contains("100 to 199"), qPrintable(why));
    QVERIFY(!st->renumberSong(list, song, 0, 40, true, &why));
    QCOMPARE(numbersIn(st, list), QStringList({ "100", "120", "120.5", "140", "200" }));
    QCOMPARE(st->undoText(), undo);
}

/* The user's case: a list per song, GO played only the first. Merged, the
   one list's chaser has every cue, the others' chasers are gone, Undo puts
   them back. */
void ShowTreeSections_Test::mergeInTheShowPlaysEveryList()
{
    FixtureGroup *g = new FixtureGroup(m_doc);
    g->setName("Front");
    m_doc->addFixtureGroup(g);
    g->assignFixture(m_fixtures[0]);
    QLCPalette *full = new QLCPalette(QLCPalette::Dimmer, m_doc);
    full->setName("Full");
    full->setValue(255);
    m_doc->addPalette(full);

    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Dance Hysteria");
    const quint32 pre = st->addCueList(prod, "00-Preshow");
    const quint32 song = st->addCueList(prod, "01-Everybody Scream");
    const quint32 p1 = st->addCue(pre, -1, "Setup");
    const quint32 s1 = st->addCue(song, -1, "Music starts");
    const quint32 s2 = st->addCue(song, 0, "Chorus");
    st->setTargetLook(p1, groupTarget(g->id()), st->lookForPalette(full->id()));
    st->setTargetLook(s1, groupTarget(g->id()), st->lookForPalette(full->id()));
    QCOMPARE(st->mainList(prod), pre);
    const quint32 songChaser = st->cueList(song)->chaser;
    QVERIFY(m_doc->function(songChaser) != nullptr);
    QCOMPARE(qobject_cast<Chaser *>(m_doc->function(st->cueList(pre)->chaser))->stepsCount(), 1);

    MergeReport report;
    QString why;
    QVERIFY2(st->mergeLists(prod, { pre, song }, &report, &why), qPrintable(why));
    QCOMPARE(st->playableLists(prod), QList<quint32>({ pre }));
    QCOMPARE(st->mainList(prod), pre);
    Chaser *ch = qobject_cast<Chaser *>(m_doc->function(st->cueList(pre)->chaser));
    QVERIFY(ch != nullptr);
    QCOMPARE(ch->stepsCount(), 3);
    QCOMPARE(st->cueOfStep(pre, 1), s1);
    QCOMPARE(st->cueOfStep(pre, 2), s2);
    QVERIFY(m_doc->function(songChaser) == nullptr);
    QCOMPARE(st->numbering(prod), Numbering::ShowPartIteration);
    QCOMPARE(titles(st->sections(pre)),
             QStringList({ "0 — 00-Preshow[0-0]", "1 — 01-Everybody Scream[1-2]" }));
    QCOMPARE(st->undoText(), QString("Merge lists into one"));

    QVERIFY(st->undo());
    QCOMPARE(st->playableLists(prod).count(), 2);
    QCOMPARE(st->cueList(song)->cues.count(), 2);
    QCOMPARE(st->numbering(prod), Numbering::None);
}

void ShowTreeSections_Test::sectionsSaveAndLoad()
{
    Production p;
    p.id = 1;
    p.name = "Show";
    p.numbering = Numbering::Hundreds;
    CueList l = listOf(2, "Show", { "100", "200" }, 10);
    SectionHead h;
    h.key = "200";
    h.name = "Everybody Scream";
    SectionHead m;
    m.cue = 10;
    m.name = "By hand";
    l.sections << h << m;
    p.lists << l;
    const QByteArray xml = productionXml(p);
    QVERIFY(xml.contains("Numbering=\"Hundreds\""));
    QXmlStreamReader r(xml);
    r.readNextStartElement();
    Production back;
    QVERIFY(ShowTree::loadXML(r, back));
    QCOMPARE(back.numbering, Numbering::Hundreds);
    QCOMPARE(back.lists.first().sections.count(), 2);
    QCOMPARE(back.lists.first().sections.at(0).key, QString("200"));
    QCOMPARE(back.lists.first().sections.at(1).cue, quint32(10));
    QCOMPARE(productionXml(back), xml);

    // An older show: no Numbering, no sections -- as it was.
    Production old;
    old.id = 1;
    old.name = "Old";
    old.lists << listOf(2, "L", { "1", "2" }, 10);
    const QByteArray oldXml = productionXml(old);
    QVERIFY(!oldXml.contains("Numbering"));
    QVERIFY(!oldXml.contains("<Section"));
    QXmlStreamReader r2(oldXml);
    r2.readNextStartElement();
    QVERIFY(ShowTree::loadXML(r2, back));
    QCOMPARE(back.numbering, Numbering::None);
    QVERIFY(back.lists.first().sections.isEmpty());
}

/* Pure: songs 0,1,2 (cues 0.0.1 | 1.0.1 1.0.2 | 2.0.1), played 2,0,1 with 1
   left out; a new song 3 follows the song before it in number order. */
void ShowTreeSections_Test::runningOrderPureRules()
{
    CueList l = listOf(2, "Show", { "0.0.1", "1.0.1", "1.0.2", "2.0.1" }, 10);
    const Numbering n = Numbering::ShowPartIteration;
    QCOMPARE(playOrder(l, n, {}), QList<int>({ 0, 1, 2, 3 }));

    auto song = [](const char *id, bool skip = false) {
        RunningSong r;
        r.id = QString::fromLatin1(id);
        r.skip = skip;
        return r;
    };
    QList<bool> skipped;
    QCOMPARE(playOrder(l, n, { song("2"), song("0"), song("1", true) }, &skipped), QList<int>({ 3, 0, 1, 2 }));
    QCOMPARE(skipped, QList<bool>({ false, true, true, false }));

    // A song the order doesn't know goes after the one before it.
    const QList<Section> secs = sectionsOf(l, n);
    QStringList ids;
    for (const RunningSong &r : resolveRunningOrder(secs, { song("2"), song("0") }))
        ids << r.id;
    QCOMPARE(ids, QStringList({ "2", "0", "1" }));
    // A song that is gone is dropped; no scheme: number order.
    QCOMPARE(resolveRunningOrder(secs, { song("9"), song("1") }).count(), 3);
    QCOMPARE(playOrder(l, Numbering::None, { song("2"), song("0") }), QList<int>({ 0, 1, 2, 3 }));
}

/* The chaser's steps come in the running order, a song left out is skipped,
   no cue moves or is renumbered, and cueOfStep follows. */
void ShowTreeSections_Test::runningOrderPlaysInTheChaser()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Show");
    const quint32 list = st->addCueList(prod, "Show");
    const quint32 a = st->addCue(list, -1, "Opener");
    QVERIFY(st->setNumbering(prod, Numbering::Hundreds));
    QString why;
    Cue c = *st->cue(a);
    c.number = "100";
    QVERIFY2(st->setCue(c, &why), qPrintable(why));
    const quint32 b = st->addCue(list, 0, "Song A");
    c = *st->cue(b);
    c.number = "200";
    QVERIFY(st->setCue(c, &why));
    const quint32 d = st->addCue(list, 1, "Song B");
    c = *st->cue(d);
    c.number = "300";
    QVERIFY(st->setCue(c, &why));

    Chaser *ch = qobject_cast<Chaser *>(m_doc->function(st->cueList(list)->chaser));
    QVERIFY(ch != nullptr);
    QCOMPARE(ch->stepsCount(), 3);
    QVERIFY(!st->hasRunningOrder(prod));

    QList<RunningSong> order = st->runningOrder(prod);
    QCOMPARE(order.count(), 3);
    QCOMPARE(order.at(0).id, QString("100"));
    std::swap(order[1], order[2]);                  // 100, 300, 200
    order[2].skip = true;                           // 200 not tonight
    QVERIFY(st->setRunningOrder(prod, order));
    QCOMPARE(st->undoText(), QString("Running order"));
    QVERIFY(st->hasRunningOrder(prod));

    QCOMPARE(st->cueOfStep(list, 0), a);
    QCOMPARE(st->cueOfStep(list, 1), d);
    QCOMPARE(st->cueOfStep(list, 2), b);
    QCOMPARE(ch->stepCue(1), QString("300"));
    QVERIFY(!ch->isStepSkipped(1));
    QVERIFY(ch->isStepSkipped(2));
    QCOMPARE(ch->nextPlayableStep(0, 1), 1);
    QCOMPARE(ch->nextPlayableStep(1, 1), -1);
    // The cues themselves stay in number order, numbers untouched.
    QCOMPARE(st->cueList(list)->cues.at(1).number, QString("200"));
    QVERIFY(!st->cueList(list)->cues.at(1).skip);
    QCOMPARE(st->runningCue(list), ShowTree::invalidId());

    // Back to number order.
    QVERIFY(st->resetRunningOrder(prod));
    QVERIFY(!st->hasRunningOrder(prod));
    QCOMPARE(st->cueOfStep(list, 1), b);
    QVERIFY(!ch->isStepSkipped(2));
    QCOMPARE(ch->stepCue(1), QString("200"));
    // The same order as number order with every song in is none.
    QVERIFY(!st->setRunningOrder(prod, st->runningOrder(prod)));
    QVERIFY(!st->hasRunningOrder(prod));
    // Undo: the order again.
    QVERIFY(st->undo());
    QVERIFY(st->hasRunningOrder(prod));
    QVERIFY(ch->isStepSkipped(2));
}

void ShowTreeSections_Test::runningOrderSavesLoadsAndResets()
{
    Production p;
    p.id = 1;
    p.name = "Show";
    p.numbering = Numbering::Hundreds;
    p.lists << listOf(2, "Show", { "100", "200" }, 10);
    QVERIFY(!productionXml(p).contains("RunningOrder"));
    RunningSong a, b;
    a.id = "200";
    b.id = "100";
    b.skip = true;
    p.runningOrder << a << b;
    const QByteArray xml = productionXml(p);
    QVERIFY(xml.contains("<RunningOrder>"));
    QXmlStreamReader r(xml);
    r.readNextStartElement();
    Production back;
    QVERIFY(ShowTree::loadXML(r, back));
    QCOMPARE(back.runningOrder.count(), 2);
    QCOMPARE(back.runningOrder.at(0).id, QString("200"));
    QVERIFY(!back.runningOrder.at(0).skip);
    QVERIFY(back.runningOrder.at(1).skip);
    QCOMPARE(back.lists.count(), 1);
    QCOMPARE(productionXml(back), xml);
}

/* Library "In this song": the same counts as usageInList, over one section
   (its cues and their sub-cues); the list's own total is unchanged. */
void ShowTreeSections_Test::usageInASection()
{
    FixtureGroup *g = new FixtureGroup(m_doc);
    g->setName("Front");
    m_doc->addFixtureGroup(g);
    g->assignFixture(m_fixtures[0]);
    QLCPalette *red = new QLCPalette(QLCPalette::Color, m_doc);
    red->setName("Red");
    red->setValue(QLCPalette::colorToString(QColor(Qt::red), QColor(Qt::black)));
    m_doc->addPalette(red);
    QLCPalette *blue = new QLCPalette(QLCPalette::Color, m_doc);
    blue->setName("Blue");
    blue->setValue(QLCPalette::colorToString(QColor(Qt::blue), QColor(Qt::black)));
    m_doc->addPalette(blue);

    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Show");
    const quint32 list = st->addCueList(prod, "Show");
    QVERIFY(st->setNumbering(prod, Numbering::ShowPartIteration));
    const quint32 a1 = st->addSection(list, "One");
    QCOMPARE(st->addCue(list, 0, "One a"), a1);
    const quint32 a2 = st->addCue(list, 0, "One b");
    const quint32 b1 = st->addSection(list, "Two");
    QList<Section> secs = st->sections(list);
    QCOMPARE(secs.count(), 2);
    st->setTargetLook(a1, groupTarget(g->id()), st->lookForPalette(red->id()));
    st->setTargetLook(a2, groupTarget(g->id()), st->lookForPalette(red->id()));
    st->setTargetLook(b1, groupTarget(g->id()), st->lookForPalette(blue->id()));

    const ShowTreeController::Usage one = st->usageInSection(list, secs.at(0));
    const ShowTreeController::Usage two = st->usageInSection(list, secs.at(1));
    QCOMPARE(one.palettes.value(red->id()), 2);
    QCOMPARE(one.palettes.value(blue->id()), 0);
    QCOMPARE(one.groups.value(g->id()), 2);
    QCOMPARE(two.palettes.value(blue->id()), 1);
    QCOMPARE(two.palettes.value(red->id()), 0);
    QCOMPARE(two.groups.value(g->id()), 1);
    // The list is both songs together.
    const ShowTreeController::Usage all = st->usageInList(list);
    QCOMPARE(all.palettes.value(red->id()), 2);
    QCOMPARE(all.palettes.value(blue->id()), 1);
    QCOMPARE(all.groups.value(g->id()), 3);
    QVERIFY(st->usageInSection(invalidId(), secs.at(0)).groups.isEmpty());
}

/* + Section made an empty cue, the first cue added came after it, and the
   song opened on a GO that changed nothing (0.7 review, the owner's pick K
   2026-12-30): the first cue added is that one. */
void ShowTreeSections_Test::theFirstCueAddedToASongIsItsEmptyOne_data()
{
    QTest::addColumn<int>("numbering");
    QTest::newRow("1.0.1") << int(Numbering::ShowPartIteration);
    QTest::newRow("100") << int(Numbering::Hundreds);
    QTest::newRow("free numbers") << int(Numbering::Manual);
}

void ShowTreeSections_Test::theFirstCueAddedToASongIsItsEmptyOne()
{
    QFETCH(int, numbering);
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Show", Numbering(numbering));
    const quint32 list = st->addCueList(prod, "Show");
    const quint32 pre = st->addCue(list, -1, "Preset");
    const quint32 song = st->addSection(list, "Finale");
    const CueList *l = st->cueList(list);
    QCOMPARE(l->cues.count(), 2);
    const QString number = st->cueNumber(*l, 1);
    const QByteArray made = productionXml(*st->production(prod));

    // Saved so, and read back so.
    QVERIFY(made.contains("NewSong=\"1\""));

    // + Cue: that one, with its number, one undo step.
    QCOMPARE(st->emptySongCue(list, 1), song);
    QCOMPARE(st->addCue(list, 1, "Verse"), song);
    l = st->cueList(list);
    QCOMPARE(l->cues.count(), 2);
    QCOMPARE(st->cueNumber(*l, 1), number);
    QCOMPARE(l->cues.at(1).name, QString("Verse"));
    QVERIFY(!productionXml(*st->production(prod)).contains("NewSong"));
    // The next one is a new cue, though the first is still empty.
    const quint32 second = st->addCue(list, 1, QString());
    QVERIFY(second != song && second != invalidId());
    QCOMPARE(st->cueList(list)->cues.count(), 3);
    QVERIFY(st->undo());
    QVERIFY(st->undo());
    QCOMPARE(productionXml(*st->production(prod)), made);

    // Added with no name, twice: two cues, not one again and again.
    QCOMPARE(st->addCue(list, 1, QString()), song);
    QVERIFY(st->addCue(list, 1, QString()) != song);
    QCOMPARE(st->cueList(list)->cues.count(), 3);
    QVERIFY(st->undo());
    QVERIFY(st->undo());

    // After a cue of the song before: there, and the new song's stays.
    const quint32 before = st->addCue(list, 0, "Go");
    QVERIFY(before != song && before != pre);
    QCOMPARE(st->cueList(list)->cues.count(), 3);
    QCOMPARE(st->emptySongCue(list, 2), song);
}

/* Anything in it, on it or said of it, and it is a cue of the show: the
   next one added comes after it. */
void ShowTreeSections_Test::aFirstCueThatHoldsAnythingStays_data()
{
    QTest::addColumn<QString>("what");
    for (const char *w : { "a layer", "a name", "a note", "a time", "block", "skip", "a crew call", "a sub-cue", "a hit",
                           "a script line", "needs work", "a colour", "a Timeline action", "a timecode", "blocking",
                           "another cue" })
        QTest::newRow(w) << QString(w);
}

void ShowTreeSections_Test::aFirstCueThatHoldsAnythingStays()
{
    QFETCH(QString, what);
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Show", Numbering::ShowPartIteration);
    const quint32 list = st->addCueList(prod, "Show");
    st->addCue(list, -1, "Preset");
    const quint32 song = st->addSection(list, "Finale");
    QCOMPARE(st->emptySongCue(list, 1), song);
    if (what == "a layer")
        QVERIFY(st->addLayer(song, groupTarget(1)) != invalidId());
    else if (what == "a name")
        QVERIFY(st->renameNode(song, "Verse"));
    else if (what == "block")
        QVERIFY(st->setCueMode(song, CueMode::Block));
    else if (what == "skip")
        QVERIFY(st->setCuesSkipped({ song }, true));
    else if (what == "a crew call")
        QVERIFY(st->setCueCall(song, m_doc->crewCalls()->addStation("Fog"), "Fog", "Fog"));
    else if (what == "a sub-cue")
        QVERIFY(st->addSubCue(song, "Flash") != invalidId());
    else if (what == "a hit")
        QVERIFY(st->addHit(HitScope::Cue, song, "Bump") != invalidId());
    else if (what == "a script line")
    {
        QVERIFY(st->setScriptText(prod, "Verse one", QString()));
        QVERIFY(st->anchorCue(prod, song, 3, ShowTreeController::ScriptMark::Go));
    }
    else if (what == "a colour")
        QVERIFY(st->setCuesColour({ song }, "#ff0000"));
    else if (what == "a Timeline action")
        QVERIFY(st->setCueTimelineAction(song, TimelineAction::Play));
    else if (what == "a timecode")
        QVERIFY(st->setCueTimecode(song, 5000));
    else if (what == "another cue")
        QVERIFY(st->duplicateCue(song) != invalidId());
    else
    {
        Cue c = *st->cue(song);
        if (what == "a time")
            c.fadeIn = 3000;
        else if (what == "a note")
            c.note = "Hold for the laugh";
        else if (what == "needs work")
            c.needsWork = true;
        else if (what == "blocking")
            c.blocking = 0;
        QVERIFY(st->setCue(c));
    }

    QCOMPARE(st->emptySongCue(list, 1), invalidId());
    QCOMPARE(st->emptySongCue(list, QStringLiteral("1.0.7")), invalidId());
    const int cues = int(st->cueList(list)->cues.count());
    const quint32 made = st->addCue(list, 1, "Chorus");
    QVERIFY(made != invalidId() && made != song);
    QCOMPARE(int(st->cueList(list)->cues.count()), cues + 1);
    const quint32 numbered = st->addCueNumbered(list, "1.0.9", "Bridge");
    QVERIFY(numbered != invalidId() && numbered != song);
    QCOMPARE(st->cueNumber(*st->cueList(list), 1), QString("1.0.1"));
}

void ShowTreeSections_Test::typedCuesStartANewSong()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Show", Numbering::ShowPartIteration);
    const quint32 list = st->addCueList(prod, "Show");
    st->addCue(list, -1, "Preset");
    ShowTreeCommand cmd(m_doc, st);
    ShowTreeCommand::Context ctx;
    ctx.production = prod;
    ctx.list = list;
    const QString before = QString::fromUtf8(productionXml(*st->production(prod)));

    // song, cue +, cue +: the song starts with the first of them.
    ShowTreeCommand::Result r = cmd.run("song \"Finale\"", ctx);
    QVERIFY2(r.ok, qPrintable(r.message));
    const quint32 song = r.context.cue;
    r = cmd.run("cue + \"Verse\"", r.context);
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(r.context.cue, song);
    QVERIFY2(r.message.contains("1.0.1") && r.message.contains("first"), qPrintable(r.message));    // it says so
    r = cmd.run("cue + \"Chorus\"", r.context);
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(numbersOf(*st->cueList(list)), QStringList({ "0.0.1", "1.0.1", "1.0.2" }));
    while (st->canUndo() && QString::fromUtf8(productionXml(*st->production(prod))) != before)
        st->undo();

    // cue <number>: the number typed, in place of the empty one.
    r = cmd.run("song \"Finale\"", ctx);
    const quint32 empty = r.context.cue;
    const ShowTreeCommand::Context inSong = r.context;
    r = cmd.run("cue 1.1.1 \"Verse\"", inSong);
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(r.context.cue, empty);
    QCOMPARE(numbersOf(*st->cueList(list)), QStringList({ "0.0.1", "1.1.1" }));
    QCOMPARE(st->cue(empty)->name, QString("Verse"));
    QCOMPARE(sectionTitle(st->sections(list).last()), QString::fromUtf8("1 — Finale"));
    QVERIFY2(r.message.contains("in place of the empty 1.0.1"), qPrintable(r.message));
    QVERIFY(st->undo());
    QCOMPARE(numbersOf(*st->cueList(list)), QStringList({ "0.0.1", "1.0.1" }));

    // Its own number: the cue that is there, named.
    r = cmd.run("cue 1.0.1 \"Verse\"", inSong);
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(numbersOf(*st->cueList(list)), QStringList({ "0.0.1", "1.0.1" }));
    r = cmd.run("cue 1.0.2 \"Chorus\"", r.context);
    QCOMPARE(numbersOf(*st->cueList(list)), QStringList({ "0.0.1", "1.0.1", "1.0.2" }));
    QVERIFY(st->undo());
    QVERIFY(st->undo());

    // Another song's number leaves this one's.
    r = cmd.run("cue 0.0.2 \"House out\"", inSong);
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(numbersOf(*st->cueList(list)), QStringList({ "0.0.1", "0.0.2", "1.0.1" }));
}

/* Delete on a song did nothing, though its menu offered it (0.7 review, the
   owner's pick C 2026-12-30). */
void ShowTreeSections_Test::deletingASongIsOneStep_data()
{
    theFirstCueAddedToASongIsItsEmptyOne_data();
}

void ShowTreeSections_Test::deletingASongIsOneStep()
{
    QFETCH(int, numbering);
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Show", Numbering(numbering));
    const quint32 list = st->addCueList(prod, "Show");
    st->addCue(list, -1, "Preset");
    QHash<QString, quint32> first;
    for (const QString &name : { QString("Opener"), QString("Ballad"), QString("Finale") })
    {
        first[name] = st->addSection(list, name);
        const int at = int(st->cueList(list)->cues.count()) - 1;
        st->addCue(list, at, name + " a");
        st->addCue(list, at, name + " b");
    }
    st->addSubCue(first["Ballad"], "Flash");
    const quint32 finale = first["Finale"];
    st->setCueCall(finale, m_doc->crewCalls()->addStation("Fog"), "Fog", "Fog");
    // Tonight's order: Finale first.
    QList<RunningSong> order = st->runningOrder(prod);
    order.move(order.count() - 1, 0);
    QVERIFY(st->setRunningOrder(prod, order));
    const QByteArray before = showXml(*st->production(prod));
    Section ballad;
    QVERIFY(st->sectionOfCue(first["Ballad"], &ballad));
    QCOMPARE(ballad.last - ballad.first, 1);

    QVERIFY(st->removeSong(list, ballad));
    QStringList names;
    for (const Section &s : st->sections(list))
        if (!s.name.isEmpty())
            names << s.name;
    QCOMPARE(names, QStringList({ "Opener", "Finale" }));
    QCOMPARE(st->cueList(list)->cues.count(), 5);
    QCOMPARE(st->cue(first["Ballad"]), static_cast<const Cue *>(nullptr));
    QCOMPARE(st->subCueList(first["Ballad"]), invalidId());
    QCOMPARE(st->production(prod)->lists.count(), 1);
    // The rest is as it was: the numbers, the calls, tonight's order.
    QCOMPARE(st->cue(finale)->calls.count(), 1);
    QStringList tonight;
    for (const RunningSong &r : st->runningOrder(prod))
        tonight << r.id;
    QCOMPARE(tonight.first(), sectionId(st->sections(list).last()));
    QVERIFY(!showXml(*st->production(prod)).contains("Ballad"));

    QVERIFY(st->undo());
    QCOMPARE(showXml(*st->production(prod)), before);
}

void ShowTreeSections_Test::typedDeleteSongAsksFirst()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Show", Numbering::ShowPartIteration);
    const quint32 list = st->addCueList(prod, "Show");
    st->addCue(list, -1, "Preset");
    st->addSection(list, "Opener");
    st->addCue(list, 1, "One");
    st->addCue(list, 1, "Two");
    st->addSection(list, "Finale");
    ShowTreeCommand cmd(m_doc, st);
    ShowTreeCommand::Context ctx;
    ctx.production = prod;
    ctx.list = list;
    const QByteArray before = showXml(*st->production(prod));

    // By its number, its name, with its row selected, and with a cue in it.
    ShowTreeCommand::Context row = ctx, in = ctx;
    row.section = "1";
    in.cue = st->cueList(list)->cues.at(2).id;
    const QList<QPair<QString, ShowTreeCommand::Context>> ways {
        { "delete song 1", ctx }, { "delete song \"Opener\"", ctx }, { "delete section Opener", ctx },
        { "delete", row }, { "delete song", row }, { "delete song", in } };
    for (const QPair<QString, ShowTreeCommand::Context> &way : ways)
    {
        ShowTreeCommand::Result r = cmd.run(way.first, way.second);
        QVERIFY2(!r.ok, qPrintable(way.first));
        QCOMPARE(r.question, QString::fromUtf8("Delete song 1 “Opener” and its 2 cues?"));
        QCOMPARE(showXml(*st->production(prod)), before);         // asked, not done
        r = cmd.run("n", way.second);
        QCOMPARE(showXml(*st->production(prod)), before);
        cmd.run(way.first, way.second);
        r = cmd.run("y", way.second);
        QVERIFY2(r.ok, qPrintable(r.message));
        QVERIFY2(r.message.contains(QString::fromUtf8("song 1 “Opener” and its 2 cues")), qPrintable(r.message));
        QCOMPARE(numbersOf(*st->cueList(list)), QStringList({ "0.0.1", "2.0.1" }));
        QCOMPARE(r.context.section, QString("2"));                      // the next song's row
        QCOMPARE(r.context.cue, invalidId());
        QVERIFY(st->undo());
        QCOMPARE(showXml(*st->production(prod)), before);
    }

    // anyway: no question. No such song: said.
    ShowTreeCommand::Result r = cmd.run("delete song 1 anyway", ctx);
    QVERIFY2(r.ok && r.question.isEmpty(), qPrintable(r.message));
    QCOMPARE(numbersOf(*st->cueList(list)), QStringList({ "0.0.1", "2.0.1" }));
    r = cmd.run("delete song 9", ctx);
    QVERIFY(!r.ok && r.question.isEmpty());
    QVERIFY2(r.message.contains("no song 9"), qPrintable(r.message));
    // `delete` with a cue selected is still that cue, without a question.
    QVERIFY(st->undo());
    r = cmd.run("delete", in);
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(numbersOf(*st->cueList(list)), QStringList({ "0.0.1", "1.0.1", "2.0.1" }));

    // In Operate its own question is the only one.
    m_doc->setMode(Doc::Operate);
    r = cmd.run("delete song 1", ctx);
    QVERIFY2(r.question.startsWith("Delete song 1"), qPrintable(r.message));
    r = cmd.run("y", ctx);
    QVERIFY2(r.ok && r.question.isEmpty(), qPrintable(r.message));
    QCOMPARE(numbersOf(*st->cueList(list)), QStringList({ "0.0.1", "2.0.1" }));
    m_doc->setMode(Doc::Design);
}

void ShowTreeSections_Test::whatGoesAndStaysWithASongIsSaid()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Show", Numbering::ShowPartIteration);
    const quint32 list = st->addCueList(prod, "Show");
    st->addSection(list, QString());
    const quint32 one = st->addCue(list, 0, "One");
    st->addSubCue(one, "Flash");
    st->addSubCue(one, "Down");
    const quint32 hit = st->addHit(HitScope::Cue, one, "Bump");
    ShowTreeCommand cmd(m_doc, st);
    QString more;
    const QList<Section> songs = st->sections(list);
    QCOMPARE(cmd.songsQuestion(list, songs, &more), QString("Delete song 0 and its 1 cue?"));
    QVERIFY2(more.contains("2 sub-cues go too") && more.contains("Its hit stays"), qPrintable(more));
    // As it said.
    QVERIFY(st->removeSong(list, songs.first()));
    QVERIFY(st->cue(hit) != nullptr);
    QVERIFY(st->cueList(list) != nullptr && st->cueList(list)->cues.isEmpty());
}

QTEST_GUILESS_MAIN(ShowTreeSections_Test)
