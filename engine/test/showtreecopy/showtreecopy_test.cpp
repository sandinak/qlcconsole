/*
  Q Light Controller Plus - Test Unit
  showtreecopy_test.cpp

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

#include <climits>
#include <QtTest>

#include "stdprelude.h"
#define private public
#include "mastertimer.h"
#undef private

#include "showtreecopy_test.h"
#include "showtreecontroller.h"
#include "fixturegroup.h"
#include "qlcpalette.h"
#include "chaser.h"
#include "fixture.h"
#include "doc.h"

using namespace ShowTree;

void ShowTreeCopy_Test::init()
{
    m_doc = new Doc(this);
    m_fixtures.clear();
    m_groups.clear();
    m_palettes.clear();
    for (int i = 0; i < 6; ++i)
    {
        Fixture *fxi = new Fixture(m_doc);
        fxi->setName(QString("Dim %1").arg(i + 1));
        fxi->setAddress(quint32(i));
        fxi->setUniverse(0);
        fxi->setChannels(1);
        m_doc->addFixture(fxi);
        m_fixtures << fxi->id();
    }
    group("Towers", { m_fixtures[0], m_fixtures[1] });
    group("Steps", { m_fixtures[2], m_fixtures[3] });
    group("Cyc", { m_fixtures[4] });
    group("US", { m_fixtures[1] });
    group("Back to Front", { m_fixtures[5] });
    for (const char *c : { "Blue", "Navy", "Red" })
        palette(QLCPalette::Color, c, QLCPalette::colorToString(QColor(Qt::blue), QColor(Qt::black)));
    palette(QLCPalette::Dimmer, "Full", 255);
    palette(QLCPalette::Dimmer, "Half", 127);
    ShowTreeController *st = m_doc->showTree();
    m_ctx = ShowTreeCommand::Context();
    m_ctx.production = st->addProduction("Fall");
    m_ctx.list = st->addCueList(m_ctx.production, "Act 1", ListMode::NonTracking);
    m_cmd = new ShowTreeCommand(m_doc, st);
}

void ShowTreeCopy_Test::cleanup()
{
    delete m_cmd;
    m_cmd = nullptr;
    delete m_doc;
    m_doc = nullptr;
}

quint32 ShowTreeCopy_Test::palette(int type, const QString &name, const QVariant &value)
{
    QLCPalette *p = new QLCPalette(QLCPalette::PaletteType(type), m_doc);
    p->setName(name);
    p->setValue(value);
    m_doc->addPalette(p);
    m_palettes.insert(name, p->id());
    return p->id();
}

quint32 ShowTreeCopy_Test::group(const QString &name, const QList<quint32> &fixtures)
{
    FixtureGroup *g = new FixtureGroup(m_doc);
    g->setName(name);
    m_doc->addFixtureGroup(g);
    for (quint32 f : fixtures)
        g->assignFixture(f);
    m_groups.insert(name, g->id());
    return g->id();
}

static Target on(quint32 group)
{
    Target t;
    t.groups << group;
    return t;
}

quint32 ShowTreeCopy_Test::cue(const QString &number, const QString &name,
                               const QList<QPair<QString, QString>> &layers)
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 id = st->addCueNumbered(m_ctx.list, number, name);
    for (const auto &l : layers)
    {
        quint32 lid = invalidId();
        for (const Layer &have : st->cue(id)->layers)
            if (have.target == on(m_groups.value(l.first)))
                lid = have.id;
        if (lid == invalidId())
            lid = st->addLayer(id, on(m_groups.value(l.first)));
        st->setLayerLook(id, lid, st->lookForPalette(m_palettes.value(l.second)));
    }
    return id;
}

const Cue *ShowTreeCopy_Test::at(const QString &number, quint32 list) const
{
    const CueList *l = m_doc->showTree()->cueList(list == 0 ? m_ctx.list : list);
    const int i = l == nullptr ? -1 : indexOfNumber(*l, number);
    return i < 0 ? nullptr : &l->cues.at(i);
}

QString ShowTreeCopy_Test::inside(const QString &number, quint32 list) const
{
    const Cue *c = at(number, list);
    if (c == nullptr)
        return QString("no cue");
    QStringList layers;
    for (const Layer &l : c->layers)
    {
        QStringList looks;
        for (const Look &look : l.looks)
            for (quint32 id : look.palettes)
                looks << m_doc->palette(id)->name();
        looks.sort();
        layers << QString("%1%2: %3").arg(l.parent == invalidId() ? "" : "- ", m_doc->showTree()->targetLabel(l.target),
                                          looks.join(", "));
    }
    return layers.join(" | ");
}

ShowTreeCommand::Result ShowTreeCopy_Test::run(const QString &line)
{
    return m_cmd->run(line, m_ctx);
}

bool ShowTreeCopy_Test::runs(const QString &line)
{
    const ShowTreeCommand::Result r = run(line);
    if (!r.ok)
        qWarning() << line << "->" << r.message;
    return r.ok;
}

QStringList ShowTreeCopy_Test::next(const QString &head) const
{
    const ShowTreeCommand::Offer offer = m_cmd->offer(head + ' ', m_ctx);
    if (!offer.reads)
        return { "doesn't read" };
    QStringList out;
    for (const ShowTreeCommand::Choice &c : offer.choices)
        out << c.name;
    return out;
}

/* A cue that has something in it is never written over without a yes. The
   question says what is there; no leaves everything; yes takes the looks
   and times and leaves what the cue is; Undo is one step. */
void ShowTreeCopy_Test::aCueOntoACueAsksFirst()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 c2 = cue("1.0.2", "Verse", { { "Towers", "Blue" }, { "Towers", "Full" }, { "Steps", "Red" } });
    const quint32 c5 = cue("1.0.5", "Chorus", { { "Cyc", "Red" } });
    {
        Cue c = *st->cue(c2);
        c.fadeIn = 2000;
        c.note = "Verse note";
        c.timecode = 1000;
        QVERIFY(st->setCue(c));
        c = *st->cue(c5);
        c.fadeIn = 500;
        c.note = "Chorus note";
        c.timecode = 9000;
        c.colour = "#ff0000";
        QVERIFY(st->setCue(c));
    }
    m_ctx.cue = c2;
    const QString before = inside("1.0.5"), undo = st->undoText();

    ShowTreeCommand::Result r = run("copy cue 1.0.2 to 1.0.5");
    QVERIFY(!r.ok);
    QCOMPARE(r.question, QString("Replace 1.0.5 Chorus? It has 1 layer. It keeps its number and name."));
    QCOMPARE(r.message, r.question);
    QVERIFY(!r.unparsed && !r.answer);
    QVERIFY(m_cmd->isAsking());
    QCOMPARE(inside("1.0.5"), before);
    QCOMPARE(st->undoText(), undo);

    r = run("n");
    QVERIFY(r.ok && r.answer && r.keepSelection);
    QCOMPARE(r.message, QString("Left as it was: nothing changed."));
    QVERIFY(!m_cmd->isAsking());
    QCOMPARE(inside("1.0.5"), before);

    QVERIFY(!run("copy cue 1.0.2 to 1.0.5").ok);
    r = run("Y");
    QVERIFY2(r.ok, qPrintable(r.message));
    QVERIFY(r.answer);
    QCOMPARE(r.message, QString::fromUtf8("✓ copied 1.0.2 Verse onto 1.0.5 Chorus"));
    QCOMPARE(r.context.cue, c5);
    QCOMPARE(inside("1.0.5"), inside("1.0.2"));
    const Cue *c = st->cue(c5);
    QCOMPARE(c->name, QString("Chorus"));
    QCOMPARE(c->number, QString("1.0.5"));
    QCOMPARE(c->note, QString("Chorus note"));
    QCOMPARE(c->colour, QString("#ff0000"));
    QCOMPARE(c->timecode, 9000);
    QCOMPARE(c->fadeIn, 2000u);
    QVERIFY(c->layers.first().id != st->cue(c2)->layers.first().id);
    // The copy is its own: a change to one leaves the other.
    QVERIFY(st->removeLayer(c5, c->layers.first().id));
    QCOMPARE(int(st->cue(c2)->layers.count()), 2);
    QVERIFY(st->undo());
    QCOMPARE(st->undoText(), QString("copy cue 1.0.2 to 1.0.5"));
    QVERIFY(st->undo());
    QCOMPARE(inside("1.0.5"), before);
    QCOMPARE(st->cue(c5)->fadeIn, 500u);
    QCOMPARE(st->undoText(), undo);

    // The selected cue, not named.
    QVERIFY(run("copy to 1.0.5").question.startsWith("Replace 1.0.5 Chorus?"));
}

void ShowTreeCopy_Test::theQuestionGoesWithAnyOtherLine()
{
    m_ctx.cue = cue("1", "Verse", { { "Towers", "Blue" } });
    cue("2", "Chorus", { { "Cyc", "Red" } });
    QVERIFY(m_cmd->isAsking() == false);
    QVERIFY(!run("copy cue 1 to 2").question.isEmpty());
    // Another line runs as it is; the y after it answers nothing.
    QVERIFY(runs("note Mind the gap"));
    QVERIFY(!m_cmd->isAsking());
    ShowTreeCommand::Result r = run("y");
    QVERIFY(!r.ok && !r.answer && r.unparsed);
    QCOMPARE(inside("2"), QString("Cyc: Red"));
    // As does what the view does on Esc.
    QVERIFY(!run("copy cue 1 to 2").question.isEmpty());
    m_cmd->dropQuestion();
    QVERIFY(!run("yes").ok);
    QCOMPARE(inside("2"), QString("Cyc: Red"));
    // The y does the line as it was typed, whatever is selected now.
    QVERIFY(!run("copy to 2").question.isEmpty());
    m_ctx.cue = at("2")->id;
    QVERIFY(runs("yes"));
    QCOMPARE(inside("2"), QString("Towers: Blue"));
}

/* Something else is in the way by the time of the yes (the mouse, a pad):
   what is there now is asked about. */
void ShowTreeCopy_Test::whatChangedSinceIsAskedAgain()
{
    ShowTreeController *st = m_doc->showTree();
    m_ctx.cue = cue("1", "Verse", { { "Towers", "Blue" } });
    const quint32 c2 = cue("2", "Chorus", { { "Cyc", "Red" } });
    const QString first = run("copy cue 1 to 2").question;
    QVERIFY(!first.isEmpty());
    st->addLayer(c2, on(m_groups.value("Steps")));
    ShowTreeCommand::Result r = run("y");
    QVERIFY(!r.ok);
    QCOMPARE(r.question, QString("Replace 2 Chorus? It has 2 layers. It keeps its number and name."));
    QCOMPARE(int(st->cue(c2)->layers.count()), 2);
    QVERIFY(runs("y"));
    QCOMPARE(inside("2"), QString("Towers: Blue"));
}

void ShowTreeCopy_Test::anywayDoesNotAsk()
{
    m_ctx.cue = cue("1", "Verse", { { "Towers", "Blue" } });
    cue("2", "Chorus", { { "Cyc", "Red" } });
    QVERIFY(runs("copy cue 1 to 2 anyway"));
    QCOMPARE(inside("2"), QString("Towers: Blue"));
}

void ShowTreeCopy_Test::aNumberNotThereIsMade()
{
    ShowTreeController *st = m_doc->showTree();
    m_ctx.cue = cue("1.0.2", "Verse", { { "Towers", "Blue" } });
    cue("1.0.9", "Last");
    cue("1.0.7", "Empty");
    ShowTreeCommand::Result r = run("copy cue 1.0.2 to 1.0.5");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(r.message, QString::fromUtf8("✓ copied 1.0.2 Verse as new cue 1.0.5"));
    QCOMPARE(inside("1.0.5"), QString("Towers: Blue"));
    QCOMPARE(at("1.0.5")->name, QString("Verse"));
    QCOMPARE(r.context.cue, at("1.0.5")->id);
    QCOMPARE(indexOfNumber(*st->cueList(m_ctx.list), "1.0.5"), 1);
    // One with nothing in it has nothing to lose.
    QVERIFY(runs("copy 1.0.2 to 1.0.7"));
    QCOMPARE(inside("1.0.7"), QString("Towers: Blue"));
    QCOMPARE(at("1.0.7")->name, QString("Empty"));
}

void ShowTreeCopy_Test::severalCuesAtOnce()
{
    ShowTreeController *st = m_doc->showTree();
    m_ctx.cue = cue("1", "A", { { "Towers", "Blue" } });
    cue("2", "B", { { "Cyc", "Red" } });
    cue("3", "C", { { "Cyc", "Blue" }, { "Steps", "Red" } });
    cue("4", "D");
    ShowTreeCommand::Result r = run("copy cue 1 to 2 thru 4, 7");
    QCOMPARE(r.question, QString("Replace 2 cues (2, 3)? They have 3 layers. They keep their numbers and names."));
    r = run("y");
    QVERIFY2(r.ok, qPrintable(r.message));
    QVERIFY(r.keepSelection);
    for (const char *n : { "2", "3", "4", "7" })
        QCOMPARE(inside(n), QString("Towers: Blue"));
    QVERIFY(st->undo());
    QCOMPARE(inside("2"), QString("Cyc: Red"));
    QCOMPARE(inside("7"), QString("no cue"));
    // Itself in the range is left alone.
    QVERIFY(!run("copy cue 1 to 1 thru 2").question.contains("2 cues"));
    r = run("copy cue 1 to 1");
    QVERIFY(!r.ok && r.question.isEmpty());
    QCOMPARE(r.message, QString("That is the same cue."));
    r = run("copy cue 1 thru 2 to 3");
    QVERIFY2(r.message.startsWith("One cue at a time"), qPrintable(r.message));
    // Numbers nothing has: new cues, from that one on.
    QVERIFY(runs("copy cue 1 thru 2 to 7"));
    QCOMPARE(inside("8"), inside("2"));
}

/* `copy cue 1 2` was, and is, for paste: no `to`, nothing written over. */
void ShowTreeCopy_Test::copyWithoutToIsStillForPaste()
{
    m_ctx.cue = cue("1", "A", { { "Towers", "Blue" }, { "Back to Front", "Red" } });
    cue("2", "B", { { "Cyc", "Red" } });
    QVERIFY(runs("copy cue 1 2"));
    QCOMPARE(int(m_cmd->clipboard.cues.count()), 2);
    QCOMPARE(inside("2"), QString("Cyc: Red"));
    QVERIFY(runs("copy layer Towers"));
    QCOMPARE(int(m_cmd->clipboard.layers.count()), 1);
    // A group with the word in its name is still that group.
    m_cmd->clipboard = ShowTreeCommand::Clipboard();
    QVERIFY(runs("copy layer Back to Front"));
    QCOMPARE(int(m_cmd->clipboard.layers.count()), 1);
    QVERIFY(runs("copy Back to Front to 2"));
    QCOMPARE(inside("2"), QString("Cyc: Red | Back to Front: Red"));
}

void ShowTreeCopy_Test::aLayerIntoOtherCues()
{
    ShowTreeController *st = m_doc->showTree();
    m_ctx.cue = cue("1.0.2", "Verse", { { "Towers", "Blue" }, { "Towers", "Full" }, { "Steps", "Red" } });
    const quint32 towers = st->cue(m_ctx.cue)->layers.first().id;
    const quint32 child = st->addChildLayer(m_ctx.cue, towers, on(m_groups.value("US")));
    st->setLayerLook(m_ctx.cue, child, st->lookForPalette(m_palettes.value("Half")));
    cue("1.0.5", "Chorus", { { "Cyc", "Red" }, { "Towers", "Red" }, { "Steps", "Blue" } });
    cue("1.0.6", "Bridge", { { "Cyc", "Red" } });
    const quint32 was = at("1.0.5")->layers.at(1).id;

    ShowTreeCommand::Result r = run("copy layer Towers to 1.0.5 thru 1.0.6");
    QCOMPARE(r.question, QString("Replace Towers in 1.0.5 Chorus? It has Colour there."));
    r = run("y");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(r.message, QString::fromUtf8("✓ copied Towers to 2 cues (1.0.5, 1.0.6)"));
    QVERIFY(r.keepSelection);
    // In its place, as the layer it was, with what is under it.
    QCOMPARE(inside("1.0.5"), QString("Cyc: Red | Towers: Blue, Full | - US: Half | Steps: Blue"));
    QCOMPARE(at("1.0.5")->layers.at(1).id, was);
    QCOMPARE(at("1.0.5")->layers.at(2).parent, was);
    QCOMPARE(inside("1.0.6"), QString("Cyc: Red | Towers: Blue, Full | - US: Half"));
    QVERIFY(at("1.0.6")->layers.at(1).id != towers);
    QVERIFY(st->undo());
    QCOMPARE(inside("1.0.5"), QString("Cyc: Red | Towers: Red | Steps: Blue"));
    QCOMPARE(inside("1.0.6"), QString("Cyc: Red"));

    // One that isn't there: no question; several layers; the word is optional.
    QVERIFY(runs("copy Towers, Steps to 1.0.6"));
    QCOMPARE(inside("1.0.6"), QString("Cyc: Red | Towers: Blue, Full | - US: Half | Steps: Red"));
    // The same again changes nothing, so it doesn't ask for Steps.
    QVERIFY(runs("copy Steps to 1.0.6"));
    // The layer selected, not named.
    m_ctx.layer = towers;
    r = run("copy to 1.0.5");
    QCOMPARE(r.question, QString("Replace Towers in 1.0.5 Chorus? It has Colour there."));
    m_ctx.layer = invalidId();
    // A cue is not made by a layer.
    r = run("copy layer Towers to 1.0.8");
    QVERIFY(!r.ok && r.question.isEmpty());
    QVERIFY2(r.message.contains("no cue 1.0.8") && r.message.contains("cue <number> makes it"), qPrintable(r.message));
}

void ShowTreeCopy_Test::aLayerFromAnotherCue()
{
    cue("1", "A", { { "Towers", "Blue" } });
    cue("2", "B", { { "Towers", "Red" } });
    m_ctx.cue = cue("3", "C", { { "Cyc", "Red" } });
    QVERIFY(runs("copy layer Towers from 1 to 3"));
    QCOMPARE(inside("3"), QString("Cyc: Red | Towers: Blue"));
    // Without a `to`, into the cue selected.
    ShowTreeCommand::Result r = run("copy Towers from 2");
    QCOMPARE(r.question, QString("Replace Towers in 3 C? It has Colour there."));
    QVERIFY(runs("y"));
    QCOMPARE(inside("3"), QString("Cyc: Red | Towers: Red"));
    // A whole cue, from: onto the one selected.
    QVERIFY(run("copy from 1").question.startsWith("Replace 3 C?"));
    QVERIFY(runs("y"));
    QCOMPARE(inside("3"), QString("Towers: Blue"));
    // As another group.
    QVERIFY(runs("copy Towers from 2 to Steps"));
    QCOMPARE(inside("3"), QString("Towers: Blue | Steps: Red"));
}

/* A layer that is on stage only because it tracks in isn't the cue's to
   copy: the cue that has it is named, and a cue's copy says what it left. */
void ShowTreeCopy_Test::aLayerThatOnlyTracksInIsSaid()
{
    ShowTreeController *st = m_doc->showTree();
    m_ctx.list = st->addCueList(m_ctx.production, "Tracks", ListMode::Tracking);
    cue("1", "A", { { "Towers", "Blue" } });
    m_ctx.cue = cue("2", "B", { { "Cyc", "Red" } });
    cue("3", "C");
    ShowTreeCommand::Result r = run("copy layer Towers to 3");
    QVERIFY(!r.ok);
    QCOMPARE(r.message, QString::fromUtf8("2 B has no layer of its own on Towers. It tracks in from 1: "
                                          "copy layer Towers from 1 to …"));
    QVERIFY(!r.unparsed);
    // Into another list, where it doesn't track: said. Its sub-cues come.
    st->addSubCue(m_ctx.cue, "Hit");
    m_ctx.cue = at("2")->id;
    r = run("copy cue 2 to 0.5");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(r.message, QString::fromUtf8("✓ copied 2 B as new cue 0.5 — Towers only tracks into 2, "
                                          "so it isn't in the copy"));
    QCOMPARE(int(st->cueList(st->subCueList(at("0.5")->id))->cues.count()), 1);
}

void ShowTreeCopy_Test::someLooksOfALayer()
{
    ShowTreeController *st = m_doc->showTree();
    m_ctx.cue = cue("1", "A", { { "Towers", "Blue" }, { "Towers", "Full" } });
    cue("2", "B", { { "Towers", "Red" }, { "Towers", "Half" } });
    cue("3", "C", { { "Towers", "Half" } });
    cue("4", "D");
    ShowTreeCommand::Result r = run("copy Towers colour to 2 thru 4");
    QCOMPARE(r.question, QString("Replace Colour on Towers in 2 B? It is Red there."));
    r = run("y");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(r.message, QString::fromUtf8("✓ copied Colour on Towers to 3 cues (2, 3, 4)"));
    // The level each has stays; a layer is made where there was none.
    QCOMPARE(inside("2"), QString("Towers: Blue, Half"));
    QCOMPARE(inside("3"), QString("Towers: Blue, Half"));
    QCOMPARE(inside("4"), QString("Towers: Blue"));
    QVERIFY(st->undo());
    QCOMPARE(inside("2"), QString("Towers: Half, Red"));
    QCOMPARE(inside("4"), QString());
    // More than one kind, and what it doesn't have.
    QVERIFY(runs("copy layer Towers colour dimmer to 2 anyway"));
    QCOMPARE(inside("2"), QString("Towers: Blue, Full"));
    r = run("copy Towers gobo to 2");
    QCOMPARE(r.message, QString("Towers has no gobo: it has Colour and Dimmer."));
    r = run("copy Towers colour to 2");
    QVERIFY(r.ok);
    QCOMPARE(r.message, QString::fromUtf8("✓ Colour on Towers is the same in 2 B already"));
}

void ShowTreeCopy_Test::aCueLook()
{
    ShowTreeController *st = m_doc->showTree();
    m_ctx.cue = cue("1", "A", { { "Towers", "Full" } });
    const quint32 c2 = cue("2", "B", { { "Towers", "Half" } });
    st->setCueLook(m_ctx.cue, st->lookForPalette(m_palettes.value("Blue")));
    QVERIFY(runs("copy cue look colour to 2"));
    QCOMPARE(int(st->cue(c2)->looks.count()), 1);
    QCOMPARE(inside("2"), QString("Towers: Half"));
    st->setCueLook(c2, st->lookForPalette(m_palettes.value("Red")));
    QCOMPARE(run("copy cue look to 2").question,
             QString("Replace the cue look Colour in 2 B? It is Red there."));
    QVERIFY(runs("y"));
    QCOMPARE(st->cue(c2)->looks.first().palettes, QList<quint32>({ m_palettes.value("Blue") }));
}

void ShowTreeCopy_Test::oneGroupLikeAnother()
{
    ShowTreeController *st = m_doc->showTree();
    m_ctx.cue = cue("1", "A", { { "Towers", "Blue" }, { "Towers", "Full" }, { "Cyc", "Red" } });
    ShowTreeCommand::Result r = run("copy layer Towers to Steps");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(r.message, QString::fromUtf8("✓ Steps in 1 A: Colour and Dimmer as Towers"));
    QCOMPARE(inside("1"), QString("Towers: Blue, Full | Cyc: Red | Steps: Blue, Full"));
    QCOMPARE(r.layer, st->cue(m_ctx.cue)->layers.last().id);
    r = run("copy Towers colour to Cyc");
    QCOMPARE(r.question, QString("Replace Colour on Cyc in 1 A?"));
    QVERIFY(runs("y"));
    QCOMPARE(inside("1"), QString("Towers: Blue, Full | Cyc: Blue | Steps: Blue, Full"));
    r = run("copy Towers to Towers");
    QCOMPARE(r.message, QString("That is the same layer."));
}

/* A list written over is the same list to everything that plays it: its
   name, its chaser and its place stay; a cue's own hit goes to the new cue
   of its number. */
void ShowTreeCopy_Test::aCueListOntoAnother()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 act1 = m_ctx.list;
    cue("1", "A", { { "Towers", "Blue" } });
    m_ctx.cue = cue("2", "B", { { "Steps", "Red" } });
    st->addSubCue(m_ctx.cue, "Boom");
    m_ctx.list = act1;
    m_ctx.cue = invalidId();

    // A new name: made, next to it.
    ShowTreeCommand::Result r = run("copy list \"Act 1\" to \"Act 2\"");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(r.message, QString::fromUtf8("✓ copied the cue list Act 1 as new list Act 2"));
    const quint32 act2 = r.context.list;
    QCOMPARE(st->cueList(act2)->name, QString("Act 2"));
    QCOMPARE(inside("2", act2), QString("Steps: Red"));
    QVERIFY(st->subCueList(at("2", act2)->id) != invalidId());

    // Act 2 has something else now, and a hit on its cue 2.
    const quint32 chaser = st->cueList(act2)->chaser;
    QVERIFY(m_doc->function(chaser) != nullptr);
    const quint32 old2 = at("2", act2)->id;
    const quint32 hit = st->addHit(HitScope::Cue, old2, "Ahhh");
    QVERIFY(hit != invalidId());
    st->addCueNumbered(act2, "3", "Extra");
    const int lists = int(st->production(m_ctx.production)->lists.count());
    r = run("copy list Act 1 to Act 2");
    QCOMPARE(r.question, QString("Replace the cue list Act 2? It has 3 cues and 1 sub-cue. It keeps its name."));
    r = run("y");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(r.context.list, act2);
    const CueList *now = st->cueList(act2);
    QCOMPARE(now->name, QString("Act 2"));
    QCOMPARE(now->chaser, chaser);
    QCOMPARE(int(now->cues.count()), 2);
    QCOMPARE(inside("1", act2), QString("Towers: Blue"));
    QVERIFY(at("2", act2)->id != old2 && at("2", act2)->id != at("2", act1)->id);
    QCOMPARE(int(st->production(m_ctx.production)->lists.count()), lists);      // the old sub-cues went, new came
    quint32 where = invalidId();
    QCOMPARE(st->hitScope(hit, &where), HitScope::Cue);
    QCOMPARE(where, at("2", act2)->id);
    const Chaser *ch = qobject_cast<Chaser *>(m_doc->function(chaser));
    QVERIFY(ch != nullptr);
    QCOMPARE(ch->stepsCount(), 2);
    QVERIFY(st->undo());
    QCOMPARE(int(st->cueList(act2)->cues.count()), 3);
    QCOMPARE(at("2", act2)->id, old2);

    r = run("copy list Act 1 to Act 1");
    QCOMPARE(r.message, QString("That is the same cue list."));
}

void ShowTreeCopy_Test::aCueListIntoAnotherProduction()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 act1 = m_ctx.list;
    cue("1", "A", { { "Towers", "Blue" } });
    const quint32 spring = st->addProduction("Spring");
    ShowTreeCommand::Result r = run("copy list Act 1 to production Spring");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(r.context.production, spring);
    QCOMPARE(st->production(spring)->lists.count(), 1);
    QCOMPARE(st->production(spring)->lists.first().name, QString("Act 1"));
    // Again: that list is there now.
    r = run("copy list to production Spring");
    QCOMPARE(r.question, QString("Replace the cue list Act 1 of Spring? It has 1 cue. It keeps its name."));
    QVERIFY(runs("y"));
    QCOMPARE(st->production(spring)->lists.count(), 1);
    QCOMPARE(m_ctx.list, act1);
    r = run("copy list Act 1 to production Summer");
    QCOMPARE(r.message, QString("No production “Summer”."));
}

void ShowTreeCopy_Test::aProductionOntoAnother()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 fall = m_ctx.production;
    cue("1", "A", { { "Towers", "Blue" } });
    const quint32 hit = st->addHit(HitScope::Production, fall, "Boom");
    st->setLayerLook(hit, st->addLayer(hit, on(m_groups.value("Cyc"))), st->lookForPalette(m_palettes.value("Red")));

    ShowTreeCommand::Result r = run("copy production Fall to Spring");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(r.message, QString::fromUtf8("✓ copied the production Fall as new production Spring"));
    const quint32 spring = r.context.production;
    QCOMPARE(st->production(spring)->name, QString("Spring"));
    st->setCurrentProduction(spring);
    const quint32 list = st->mainList(spring), chaser = st->cueList(list)->chaser;
    const quint32 springHit = st->production(spring)->looks()->cues.first().id;
    const quint32 collection = st->cue(springHit)->collection;
    QVERIFY(collection != invalidId() && m_doc->function(chaser) != nullptr);
    st->addCueNumbered(list, "2", "Extra");
    st->addCueList(spring, "Old one");

    r = run("copy production Fall to Spring");
    QCOMPARE(r.question, QString("Replace the production Spring? It has 2 cue lists, 2 cues and 1 hit. It keeps its "
                                 "name. It is the current production, the one GO plays."));
    r = run("y");
    QVERIFY2(r.ok, qPrintable(r.message));
    const Production *p = st->production(spring);
    QVERIFY(p != nullptr);
    QCOMPARE(p->name, QString("Spring"));
    QCOMPARE(st->currentProduction(), spring);
    // GO, and a button on the hit, play the copy.
    QCOMPARE(st->mainList(spring), list);
    QCOMPARE(st->cueList(list)->chaser, chaser);
    QCOMPARE(int(st->cueList(list)->cues.count()), 1);
    QCOMPARE(p->looks()->cues.first().collection, collection);
    QVERIFY(p->looks()->cues.first().id != hit);
    for (const CueList &l : p->lists)
        QVERIFY(l.name != "Old one");
    QCOMPARE(st->production(fall)->lists.count(), 2);
    QVERIFY(st->undo());
    QCOMPARE(int(st->cueList(list)->cues.count()), 2);
    // Its name alone is enough.
    QVERIFY(run("copy Fall to Spring").question.startsWith("Replace the production Spring?"));
}

void ShowTreeCopy_Test::aRunningListIsNotReplaced()
{
    ShowTreeController *st = m_doc->showTree();
    cue("1", "A", { { "Towers", "Blue" } });
    QVERIFY(runs("copy list Act 1 to Act 2"));
    quint32 act2 = invalidId();
    for (const CueList &l : st->production(m_ctx.production)->lists)
        if (l.name == "Act 2")
            act2 = l.id;
    Chaser *ch = qobject_cast<Chaser *>(m_doc->function(st->cueList(act2)->chaser));
    QVERIFY(ch != nullptr);
    m_doc->setMode(Doc::Operate);
    st->allowOperateEdits();
    ch->start(m_doc->masterTimer(), FunctionParent::master());
    for (int i = 0; i < 5; ++i)
        m_doc->masterTimer()->timerTick();
    QVERIFY(st->runningCue(act2) != invalidId());
    ShowTreeCommand::Result r = run("copy list Act 1 to Act 2 anyway");
    QVERIFY(!r.ok);
    QCOMPARE(r.message, QString("Act 2 is running: stop it first."));
    r = run("copy cue 1 to 1");
    ch->stop(FunctionParent::master());
    m_doc->masterTimer()->timerTick();
    m_doc->setMode(Doc::Design);
}

void ShowTreeCopy_Test::aPaletteReplaced()
{
    ShowTreeController *st = m_doc->showTree();
    cue("1", "A", { { "Towers", "Blue" }, { "Towers", "Full" }, { "Steps", "Blue" } });
    m_ctx.cue = cue("2", "B", { { "Towers", "Blue" }, { "Cyc", "Red" } });
    const quint32 c3 = cue("3", "C", { { "Cyc", "Red" } });
    st->setCueLook(c3, st->lookForPalette(m_palettes.value("Blue")));
    // The selected cue only.
    ShowTreeCommand::Result r = run("replace Blue with Navy");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(r.message, QString::fromUtf8("✓ Blue is Navy now in 1 look of 2 B"));
    QCOMPARE(inside("1"), QString("Towers: Blue, Full | Steps: Blue"));
    QCOMPARE(inside("2"), QString("Towers: Navy | Cyc: Red"));
    QVERIFY(st->undo());
    QCOMPARE(inside("2"), QString("Towers: Blue | Cyc: Red"));
    // Cues named, and the list; one undo step.
    QVERIFY(runs("replace Blue with Navy 1 thru 2"));
    QCOMPARE(inside("1"), QString("Towers: Full, Navy | Steps: Navy"));
    QCOMPARE(st->cue(c3)->looks.first().palettes, QList<quint32>({ m_palettes.value("Blue") }));
    QVERIFY(st->undo());
    r = run("replace Blue with Navy list");
    QCOMPARE(r.message, QString::fromUtf8("✓ Blue is Navy now in 4 looks of 3 cues"));
    QCOMPARE(st->cue(c3)->looks.first().palettes, QList<quint32>({ m_palettes.value("Navy") }));
    QVERIFY(st->undo());
    QCOMPARE(inside("1"), QString("Towers: Blue, Full | Steps: Blue"));
    // The colour an effect was given goes with it.
    Look fx;
    fx.key = QString(KeyEffectPrefix) + "Sinelon";
    fx.palettes << palette(QLCPalette::Effect, "Sinelon", QVariant());
    fx.own << m_palettes.value("Blue");
    const quint32 c4 = cue("4", "D", { { "Cyc", "Red" } });
    const quint32 cyc = st->cue(c4)->layers.first().id;
    QVERIFY(st->setLayerLook(c4, cyc, fx));
    QVERIFY(runs("replace Blue with Navy 4"));
    QCOMPARE(st->cue(c4)->layer(cyc)->look(fx.key)->own, QList<quint32>({ m_palettes.value("Navy") }));
    QVERIFY(st->undo());

    r = run("replace Navy with Blue list");
    QVERIFY(!r.ok);
    QCOMPARE(r.message, QString("“Navy” isn't used in Act 1."));
    r = run("replace Blue with Full");
    QCOMPARE(r.message, QString("“Blue” is Colour and “Full” is Dimmer: replace a palette with one of its kind."));
    r = run("replace Blue with Nvay");
    QVERIFY(!r.ok && r.unparsed);
}

void ShowTreeCopy_Test::whatDoesNotReadIsSaid()
{
    m_ctx.cue = cue("1", "A", { { "Towers", "Blue" } });
    cue("2", "B", { { "Towers", "Red" } });
    ShowTreeCommand::Result r = run("copy Twoers to 2");
    QVERIFY(!r.ok && r.unparsed);
    QCOMPARE(r.message, QString("Don't know “Twoers”."));
    QCOMPARE(m_cmd->suggest("copy Twoers to 2", m_ctx), QString("copy Towers to 2"));
    r = run("copy cue 1 to the end of the list");
    QVERIFY(!r.ok && r.unparsed);
    QCOMPARE(m_cmd->classifyFailure("copy cue 1 to the end of the list", m_ctx).kind, ShowTreeCommand::Failure::Language);
    r = run("copy cue 9 to 2");
    QVERIFY2(r.message.contains("no cue 9"), qPrintable(r.message));
    r = run("copy list Act 7 to Act 8");
    QCOMPARE(r.message, QString("No cue list “Act 7”."));
    QVERIFY(!run("copy to").ok);
    QVERIFY(!run("copy cue 1 to").ok);
    // A name that is a list's and a production's: which.
    m_doc->showTree()->addCueList(m_ctx.production, "Fall");
    r = run("copy Fall to Spring");
    QVERIFY(!r.ok && r.needsQuotes);
    QVERIFY(r.message.contains("a cue list and a production"));
    // Two ways to read it: quotes.
    m_doc->showTree()->addCueList(m_ctx.production, "Day");
    m_doc->showTree()->addCueList(m_ctx.production, "Day to Night");
    r = run("copy list Day to Night to Dawn");
    QVERIFY(!r.ok && r.needsQuotes);
    QVERIFY(runs("copy list \"Day to Night\" to Dawn"));
    QCOMPARE(inside("2"), QString("Towers: Red"));
}

void ShowTreeCopy_Test::tabOffersWhatFits()
{
    ShowTreeController *st = m_doc->showTree();
    m_ctx.cue = cue("1", "A", { { "Towers", "Blue" }, { "Towers", "Full" }, { "Steps", "Red" } });
    cue("2", "B", { { "Cyc", "Red" } });
    st->addCueList(m_ctx.production, "Act 2");
    st->addProduction("Spring");
    // This cue's own layers first, then the kinds of thing.
    QCOMPARE(next("copy"), QStringList({ "Towers", "Steps", "cue", "layer", "list", "production", "song", "times", "hit", "to",
                                             "before", "after", "1", "2" }));
    QVERIFY(m_cmd->offer("copy ", m_ctx).typeIn.isEmpty());         // what is copied is there
    // After a layer: some of its looks, where to, where from.
    QStringList n = next("copy Towers");
    QVERIFY(n.contains("to") && n.contains("from") && n.contains("colour") && n.contains("dimmer"));
    QCOMPARE(next("copy layer Steps").mid(0, 2), QStringList({ "to", "from" }));
    QVERIFY(next("copy Towers colour").contains("to"));
    QCOMPARE(next("copy Towers from"), QStringList({ "1", "2" }));
    QCOMPARE(next("copy Cyc from 2"), QStringList({ "to", "anyway" }));
    // Where: cues, and the other lights; a cue to another cue, or into a list.
    n = next("copy Towers to");
    QVERIFY(!n.contains("1") && n.contains("2") && n.contains("Steps") && n.contains("Cyc") && !n.contains("Towers"));
    QCOMPARE(next("copy layer Towers to"), QStringList({ "2" }));
    QCOMPARE(next("copy cue 1 to"), QStringList({ "2", "Act 2" }));
    QCOMPARE(next("copy cue 1").first(), QString("to"));
    QCOMPARE(next("copy cue 1 to 2"), QStringList({ "thru", "anyway" }));
    QCOMPARE(next("copy cue 1 to 1 thru"), QStringList({ "2" }));
    // Lists and productions by name, not onto the one that is copied; to, for
    // the one selected, last.
    QCOMPARE(next("copy list"), QStringList({ "Act 1", "Act 2", "to" }));
    QCOMPARE(next("copy list Act 1"), QStringList({ "to" }));
    QCOMPARE(next("copy list Act 1 to"), QStringList({ "production", "Act 2" }));
    QCOMPARE(m_cmd->offer("copy list Act 1 to ", m_ctx).typeIn, QString("a new name"));
    QCOMPARE(next("copy list Act 1 to production"), QStringList({ "Spring" }));
    QCOMPARE(next("copy production Fall to"), QStringList({ "Spring" }));
    // replace: what the list uses first, then with, then the others of its kind.
    QCOMPARE(next("replace"), QStringList({ "Blue", "Full", "Red", "Half", "Navy" }));
    QCOMPARE(next("replace Blue"), QStringList({ "with" }));
    QCOMPARE(next("replace Blue with"), QStringList({ "Red", "Navy" }));
    QCOMPARE(next("replace Blue with Navy"), QStringList({ "list", "1", "2" }));
    QCOMPARE(next("replace Blue with Navy 1"), QStringList({ "thru" }));
    // What Tab gives runs.
    QCOMPARE(m_cmd->complete("copy Tow", m_ctx), QString("copy Towers "));
    QCOMPARE(m_cmd->complete("copy Towers col", m_ctx), QString("copy Towers colour "));
    QCOMPARE(m_cmd->complete("replace Bl", m_ctx), QString("replace Blue "));
}

/****************************************************************************
 * Times, hits, songs; move and swap
 ****************************************************************************/

/* copy times 1.0.2 to 1.0.5: the fades, their curve and the hold; the looks
   stay. Times that are there are asked about. */
void ShowTreeCopy_Test::onlyTheTimes()
{
    ShowTreeController *st = m_doc->showTree();
    m_ctx.cue = cue("1", "A", { { "Towers", "Blue" } });
    const quint32 c2 = cue("2", "B", { { "Steps", "Red" } });
    QVERIFY(runs("fade 3 out 2 1"));
    QVERIFY(runs("hold 4 1"));
    const int depth = st->undoDepth();
    ShowTreeCommand::Result r = run("copy times 1 to 2");
    QVERIFY2(r.ok, qPrintable(r.message + r.question));       // nothing set there: nothing to ask
    QCOMPARE(st->undoDepth(), depth + 1);
    QCOMPARE(st->cue(c2)->fadeIn, 3000U);
    QCOMPARE(st->cue(c2)->fadeOut, 2000U);
    QCOMPARE(st->cue(c2)->hold, 4000U);
    QCOMPARE(inside("2"), QString("Steps: Red"));
    QCOMPARE(r.message, QString::fromUtf8("✓ copied the times of 1 A to 2 B: fades in 3 s, out 2 s, holds 4 s"));
    QCOMPARE(run("copy times 1 to 2").message, QString::fromUtf8("✓ 2 B has the times of 1 A already"));

    QVERIFY(runs("fade 7 2"));
    r = run("copy times to 2");                         // the selected cue's
    QCOMPARE(r.question, QString("Replace the times of 2 B? It fades in 7 s, out 7 s, holds 4 s."));
    QCOMPARE(st->cue(c2)->fadeIn, 7000U);
    QVERIFY(runs("y"));
    QCOMPARE(st->cue(c2)->fadeIn, 3000U);
    // A number no cue has isn't made of times alone.
    r = run("copy times 1 to 9");
    QVERIFY(!r.ok);
    QVERIFY2(r.message.contains("no cue 9"), qPrintable(r.message));
    QVERIFY(!st->canRedo());
}

/* copy 1.H1 to 2: the hit is cue 2's too, with its own number there. */
void ShowTreeCopy_Test::aHitToAnotherCue()
{
    ShowTreeController *st = m_doc->showTree();
    m_ctx.cue = cue("1", "A", { { "Towers", "Blue" } });
    const quint32 c2 = cue("2", "B", { }), c3 = cue("3", "C", { });
    const quint32 stab = st->addHit(HitScope::Cue, m_ctx.cue, "Stab");
    QVERIFY(st->setLayerLook(stab, st->addLayer(stab, on(m_groups.value("Cyc"))),
                             st->lookForPalette(m_palettes.value("Red"))));
    ShowTreeCommand::Result r = run("copy 1.H1 to 2");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(r.message, QString::fromUtf8("✓ copied 1.H1 Stab as 2.H1 Stab"));
    QCOMPARE(st->hitsAt(HitScope::Cue, c2).count(), 1);
    const quint32 copy = st->hitsAt(HitScope::Cue, c2).first();
    QCOMPARE(r.context.cue, copy);
    QCOMPARE(st->cue(copy)->layers.count(), 1);
    QCOMPARE(st->hitsAt(HitScope::Cue, m_ctx.cue).count(), 1);
    QVERIFY(st->undo());
    QVERIFY(st->hitsAt(HitScope::Cue, c2).isEmpty());
    // By its name, and into several.
    QVERIFY(runs("copy hit \"Stab\" to 2 thru 3"));
    QCOMPARE(st->hitsAt(HitScope::Cue, c2).count(), 1);
    QCOMPARE(st->hitsAt(HitScope::Cue, c3).count(), 1);
    QCOMPARE(run("copy hit Sting to 2").message, QString("No hit “Sting”."));
    // Two are called Stab, neither at the selected cue: which.
    m_ctx.cue = cue("4", "D", { });
    r = run("copy hit Stab to 4");
    QVERIFY(!r.ok);
    QVERIFY2(r.message.startsWith("3 hits are called"), qPrintable(r.message));
}

void ShowTreeCopy_Test::aHitOntoAHit()
{
    ShowTreeController *st = m_doc->showTree();
    m_ctx.cue = cue("1", "A", { });
    const quint32 c2 = cue("2", "B", { });
    const quint32 stab = st->addHit(HitScope::Cue, m_ctx.cue, "Stab"), slam = st->addHit(HitScope::Cue, c2, "Slam");
    for (const auto &h : { qMakePair(stab, QString("Red")), qMakePair(slam, QString("Blue")) })
        QVERIFY(st->setLayerLook(h.first, st->addLayer(h.first, on(m_groups.value("Cyc"))),
                                 st->lookForPalette(m_palettes.value(h.second))));
    ShowTreeCommand::Result r = run("copy 1.H1 to 2.H1");
    QCOMPARE(r.question, QString("Replace 2.H1 Slam? It has 1 layer. It keeps its number and name."));
    QVERIFY(runs("y"));
    QCOMPARE(st->cue(slam)->layers.first().looks.first().palettes, QList<quint32>({ m_palettes.value("Red") }));
    QCOMPARE(st->cue(slam)->name, QString("Slam"));
    QCOMPARE(st->hitCode(slam), QString("2.H1"));
    QVERIFY(!run("copy 1.H1 to 2, 2.H1").ok);               // a cue and a hit
    QVERIFY(!run("copy cue 1 to 2.H1 anyway").ok);
}

/* copy song "Opener" to "Finale": its cues in place of the other's, numbered
   in it. The other keeps its number, name and start. */
void ShowTreeCopy_Test::aSongOntoAnother()
{
    ShowTreeController *st = m_doc->showTree();
    QVERIFY(st->setNumbering(m_ctx.production, Numbering::ShowPartIteration));
    m_ctx.cue = cue("1.0.1", "Lights up", { { "Towers", "Blue" } });
    const quint32 verse = cue("1.0.2", "Verse", { { "Steps", "Red" } });
    const quint32 finale = cue("2.0.1", "Bow", { { "Cyc", "Red" } });
    cue("3.0.1", "Out", { });
    QVERIFY(runs("cue 1.0.1"));
    QVERIFY(runs("section rename \"Opener\""));
    const QList<Section> secs = st->sections(m_ctx.list);
    QCOMPARE(secs.count(), 3);
    QVERIFY(st->setSectionName(m_ctx.list, secs.at(1), "Finale"));
    QVERIFY(st->setSectionStart(m_ctx.list, st->sections(m_ctx.list).at(0), 10000));
    QVERIFY(st->setCueTimecode(verse, 15000));
    QVERIFY(st->setSectionStart(m_ctx.list, st->sections(m_ctx.list).at(1), 60000));
    QVERIFY(st->setCueLink(verse, m_ctx.cue, ShowTree::Cue::LoopNone));
    const quint32 stab = st->addHit(HitScope::Cue, finale, "Stab");
    m_ctx.cue = st->addSubCue(verse, "Sub");
    QVERIFY(m_ctx.cue != invalidId());
    m_ctx.cue = verse;

    ShowTreeCommand::Result r = run("copy song Opener to Finale");
    QVERIFY2(r.question.startsWith("Replace the song 2 — Finale? It has 1 cue."), qPrintable(r.question + r.message));
    const int depth = st->undoDepth();
    QVERIFY(runs("y"));
    QCOMPARE(st->undoDepth(), depth + 1);
    const CueList *l = st->cueList(m_ctx.list);
    QStringList numbers;
    for (const Cue &c : l->cues)
        numbers << c.number + ' ' + c.name;
    QCOMPARE(numbers, QStringList({ "1.0.1 Lights up", "1.0.2 Verse", "2.0.1 Lights up", "2.0.2 Verse", "3.0.1 Out" }));
    QCOMPARE(inside("2.0.1"), QString("Towers: Blue"));
    QCOMPARE(st->sections(m_ctx.list).at(1).name, QString("Finale"));
    // Its time counts from the other song's start, its link stays inside it.
    QCOMPARE(at("2.0.2")->timecode, 65000);
    QCOMPARE(at("2.0.2")->link, at("2.0.1")->id);
    QCOMPARE(at("1.0.2")->link, at("1.0.1")->id);
    QVERIFY(st->subCueList(at("2.0.2")->id) != invalidId());
    // The hit that lived at 2.0.1 lives at the new 2.0.1.
    quint32 home = invalidId();
    QCOMPARE(st->hitScope(stab, &home), HitScope::Cue);
    QCOMPARE(home, at("2.0.1")->id);
    // The original's are its own.
    QVERIFY(st->undo());
    QCOMPARE(st->cueList(m_ctx.list)->cues.count(), 4);
    QCOMPARE(inside("2.0.1"), QString("Cyc: Red"));
    QCOMPARE(run("copy song Opener to Opener").message, QString("That is the same song."));
    QCOMPARE(run("copy song Encore to Finale").message, QString("No song “Encore” in Act 1."));
}

void ShowTreeCopy_Test::aSongAsANewOne()
{
    ShowTreeController *st = m_doc->showTree();
    QVERIFY(st->setNumbering(m_ctx.production, Numbering::ShowPartIteration));
    m_ctx.cue = cue("1.0.1", "Lights up", { { "Towers", "Blue" } });
    cue("1.1.1", "Verse", { { "Steps", "Red" } });
    cue("2.0.1", "Bow", { });
    // The song selected, to a name no song has: the last one, no question.
    ShowTreeCommand::Result r = run("copy song to \"Encore\"");
    QVERIFY2(r.ok, qPrintable(r.message + r.question));
    QCOMPARE(inside("3.0.1"), QString("Towers: Blue"));
    QCOMPARE(inside("3.1.1"), QString("Steps: Red"));
    QCOMPARE(st->sections(m_ctx.list).last().name, QString("Encore"));
    QCOMPARE(r.context.cue, at("3.0.1")->id);
    // A number no song has is not a name.
    r = run("copy song 1 to 7");
    QVERIFY(!r.ok);
    QVERIFY2(r.message.contains("needs a name"), qPrintable(r.message));
    // By its number, onto the empty one + Section makes: nothing to ask.
    QVERIFY(runs("section \"Reprise\""));
    QVERIFY(runs("copy song 1 to Reprise"));
    QCOMPARE(inside("4.0.1"), QString("Towers: Blue"));
    QCOMPARE(st->sections(m_ctx.list).count(), 4);
}

void ShowTreeCopy_Test::aSongIntoAnotherList()
{
    ShowTreeController *st = m_doc->showTree();
    QVERIFY(st->setNumbering(m_ctx.production, Numbering::ShowPartIteration));
    m_ctx.cue = cue("1.0.1", "Lights up", { { "Towers", "Blue" } });
    QVERIFY(runs("section rename Opener"));
    const quint32 first = m_ctx.list;
    const quint32 act2 = st->addCueList(m_ctx.production, "Act 2", ListMode::NonTracking);
    m_ctx.list = act2;
    cue("1.0.1", "Second half", { });
    m_ctx.list = first;
    ShowTreeCommand::Result r = run("copy song Opener to list \"Act 2\"");
    QVERIFY2(r.ok, qPrintable(r.message + r.question));
    QCOMPARE(inside("2.0.1", act2), QString("Towers: Blue"));
    QCOMPARE(st->sections(act2).last().name, QString("Opener"));
    QCOMPARE(r.context.list, act2);
    // Again: that song is there now, and it asks.
    r = run("copy song Opener to list \"Act 2\"");
    QVERIFY2(r.question.startsWith("Replace the song 2 — Opener?"), qPrintable(r.question + r.message));
    QVERIFY(run("n").answer);
}

/* move layer Towers to 2: it is in 2 and not in 1, in one step. */
void ShowTreeCopy_Test::aLayerMovedToAnotherCue()
{
    ShowTreeController *st = m_doc->showTree();
    m_ctx.cue = cue("1", "A", { { "Towers", "Blue" }, { "Steps", "Red" } });
    const quint32 c2 = cue("2", "B", { });
    cue("3", "C", { { "Steps", "Full" } });
    int depth = st->undoDepth();
    ShowTreeCommand::Result r = run("move layer Towers to 2");
    QVERIFY2(r.ok, qPrintable(r.message + r.question));
    QCOMPARE(r.message, QString::fromUtf8("✓ moved Towers from 1 A to 2 B"));
    QCOMPARE(inside("1"), QString("Steps: Red"));
    QCOMPARE(inside("2"), QString("Towers: Blue"));
    QCOMPARE(st->undoDepth(), depth + 1);
    QCOMPARE(r.context.cue, c2);
    // One there: it asks as a copy does, and n leaves both.
    r = run("move layer Steps to 3");
    QVERIFY(!r.question.isEmpty());
    QVERIFY(run("n").answer);
    QCOMPARE(inside("1"), QString("Steps: Red"));
    QCOMPARE(inside("3"), QString("Steps: Full"));
    // To other lights in the same cue.
    QVERIFY(runs("move layer Steps to Cyc"));
    QCOMPARE(inside("1"), QString("Cyc: Red"));
    // Not to two places, nor one look.
    QVERIFY(!run("move layer Cyc to 2 thru 3").ok);
    QVERIFY(!run("move layer Cyc colour to 2").ok);
    // The other move is as it was.
    QVERIFY(runs("move 1 after 2 points"));
}

/* swap 1 3: each is where the other was, with all it had; the numbers and
   the times on the clock stay. */
void ShowTreeCopy_Test::twoCuesSwapped()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 c1 = cue("1", "A", { { "Towers", "Blue" } });
    m_ctx.cue = cue("2", "B", { });
    const quint32 c3 = cue("3", "C", { { "Steps", "Red" } });
    QVERIFY(st->setCueTimecode(c1, 1000));
    QVERIFY(st->setCueTimecode(c3, 3000));
    QVERIFY(runs("note 1 \"Wait for the bow\""));
    QVERIFY(runs("fade 3 3"));
    const quint32 stab = st->addHit(HitScope::Cue, c1, "Stab");
    const quint32 sub = st->addSubCue(c3, "Sub");
    QVERIFY(sub != invalidId());
    const int depth = st->undoDepth();
    ShowTreeCommand::Result r = run("swap 1 3");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(st->undoDepth(), depth + 1);
    QCOMPARE(r.message, QString::fromUtf8("✓ swapped: 1 C and 3 A"));
    QCOMPARE(inside("1"), QString("Steps: Red"));
    QCOMPARE(inside("3"), QString("Towers: Blue"));
    QCOMPARE(at("1")->fadeIn, 3000U);
    QCOMPARE(at("3")->note, QString("Wait for the bow"));
    QVERIFY(at("1")->note.isEmpty());
    QCOMPARE(at("1")->timecode, 1000);
    QCOMPARE(at("3")->timecode, 3000);
    QCOMPARE(st->hitCode(stab), QString("3.H1"));
    QVERIFY(st->subCueList(at("1")->id) != invalidId());
    QVERIFY(st->subCueList(at("3")->id) == invalidId());
    QVERIFY(st->undo());
    QCOMPARE(inside("1"), QString("Towers: Blue"));
    QCOMPARE(st->hitCode(stab), QString("1.H1"));
    QCOMPARE(at("1")->note, QString("Wait for the bow"));

    QCOMPARE(run("swap 1 1").message, QString("That is the same cue."));
    QVERIFY(!run("swap 1 9").ok);
    QVERIFY(!run("swap 1").ok);
}

/* The first cue of a song swapped with another song's: the songs keep their
   names (a song's name follows its first cue when that is renumbered). */
void ShowTreeCopy_Test::twoSongHeadsSwappedLeaveTheSongs()
{
    ShowTreeController *st = m_doc->showTree();
    QVERIFY(st->setNumbering(m_ctx.production, Numbering::ShowPartIteration));
    m_ctx.cue = cue("1.0.1", "A", { { "Towers", "Blue" } });
    cue("2.0.1", "B", { { "Steps", "Red" } });
    QVERIFY(st->setSectionName(m_ctx.list, st->sections(m_ctx.list).at(0), "Opener"));
    QVERIFY(st->setSectionName(m_ctx.list, st->sections(m_ctx.list).at(1), "Finale"));
    QVERIFY(runs("swap 1.0.1 2.0.1"));
    QCOMPARE(at("1.0.1")->name, QString("B"));
    QCOMPARE(st->sections(m_ctx.list).at(0).name, QString("Opener"));
    QCOMPARE(st->sections(m_ctx.list).at(1).name, QString("Finale"));
}

void ShowTreeCopy_Test::twoGroupsSwapped()
{
    ShowTreeController *st = m_doc->showTree();
    m_ctx.cue = cue("1", "A", { { "Towers", "Blue" }, { "Steps", "Red" }, { "Cyc", "Full" } });
    cue("2", "B", { { "Towers", "Full" } });
    cue("3", "C", { { "Cyc", "Red" } });
    ShowTreeCommand::Result r = run("swap Towers Steps");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(r.message, QString::fromUtf8("✓ swapped Towers and Steps in 1 A"));
    QCOMPARE(inside("1"), QString("Steps: Blue | Towers: Red | Cyc: Full"));
    QCOMPARE(inside("2"), QString("Towers: Full"));
    QVERIFY(st->undo());
    r = run("swap Towers with Steps list");
    QCOMPARE(r.message, QString::fromUtf8("✓ swapped Towers and Steps in 2 cues of Act 1"));
    QCOMPARE(inside("1"), QString("Steps: Blue | Towers: Red | Cyc: Full"));
    QCOMPARE(inside("2"), QString("Steps: Full"));
    QVERIFY(st->undo());
    QVERIFY(runs("swap Towers Steps 2 thru 3"));
    QCOMPARE(inside("1"), QString("Towers: Blue | Steps: Red | Cyc: Full"));
    QCOMPARE(inside("2"), QString("Steps: Full"));
    r = run("swap Towers Steps 3");
    QVERIFY(!r.ok);
    QCOMPARE(r.message, QString("No layer of its own on Towers or Steps in 3 C."));
    // Two or one? Say with.
    r = run("swap Towers Steps Cyc");
    QVERIFY(!r.ok && r.needsQuotes);
    QVERIFY(!run("swap Towers Towers").ok);
    QVERIFY(!run("swap Towers Nope").ok);
    QVERIFY(runs("swap Towers with Back to Front"));
    QCOMPARE(inside("1"), QString("Back to Front: Blue | Steps: Red | Cyc: Full"));
}

void ShowTreeCopy_Test::dupWithAToIsCopy()
{
    m_ctx.cue = cue("1", "A", { { "Towers", "Blue" } });
    cue("2", "B", { { "Steps", "Red" } });
    ShowTreeCommand::Result r = run("dup cue 1 to 2");
    QVERIFY(!r.question.isEmpty());
    QVERIFY(runs("y"));
    QCOMPARE(inside("2"), QString("Towers: Blue"));
    QVERIFY(runs("dup to 5"));
    QCOMPARE(inside("5"), QString("Towers: Blue"));
    // Alone: a copy right after it.
    QVERIFY(runs("dup points"));
    QCOMPARE(m_doc->showTree()->cueList(m_ctx.list)->cues.count(), 4);
}

/* With several cues selected in the tree, or named first (cue 1 thru 3 …):
   replace, swap and copy … from do them all; a copy that doesn't say which
   cue it is from asks for it, and changes nothing. */
void ShowTreeCopy_Test::severalCuesSelected()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 c1 = cue("1", "A", { { "Towers", "Blue" } });
    const quint32 c2 = cue("2", "B", { { "Towers", "Blue" }, { "Steps", "Red" } });
    const quint32 c3 = cue("3", "C", { { "Cyc", "Blue" } });
    m_ctx.cue = c1;
    m_ctx.cues = { c1, c2 };
    int depth = st->undoDepth();
    ShowTreeCommand::Result r = run("replace Blue with Navy");
    QVERIFY2(r.ok && r.keepSelection, qPrintable(r.message));
    QCOMPARE(st->undoDepth(), depth + 1);
    QCOMPARE(inside("1"), QString("Towers: Navy"));
    QCOMPARE(inside("2"), QString("Towers: Navy | Steps: Red"));
    QCOMPARE(inside("3"), QString("Cyc: Blue"));
    QVERIFY(runs("swap Towers Cyc"));
    QCOMPARE(inside("1"), QString("Cyc: Navy"));
    QCOMPARE(inside("2"), QString("Cyc: Navy | Steps: Red"));
    // swap alone: the two selected.
    QVERIFY(runs("swap"));
    QCOMPARE(inside("1"), QString("Cyc: Navy | Steps: Red"));
    QCOMPARE(inside("2"), QString("Cyc: Navy"));
    // From one cue into those selected.
    QVERIFY(runs("copy Cyc from 3 anyway"));
    QCOMPARE(inside("1"), QString("Cyc: Blue | Steps: Red"));
    QCOMPARE(inside("2"), QString("Cyc: Blue"));

    // Which of the two is copied? It says so, and nothing changes.
    depth = st->undoDepth();
    for (const char *line : { "copy to 3", "copy Cyc to 3", "copy layer Cyc to 3", "copy times to 3", "move layer Cyc to 3" })
    {
        r = run(line);
        QVERIFY2(!r.ok && r.question.isEmpty() && r.message.startsWith("2 cues are selected"),
                 qPrintable(QString("%1: %2").arg(line, r.message)));
    }
    QCOMPARE(st->undoDepth(), depth);
    // Named, it is that one.
    QVERIFY(runs("copy cue 1 to 3 anyway"));
    QCOMPARE(inside("3"), QString("Cyc: Blue | Steps: Red"));

    // The cues named first, as `cue 1 thru 3 skip`.
    m_ctx.cue = c3;
    m_ctx.cues = { c3 };
    QVERIFY(runs("cue 1 thru 3 replace Blue with Red"));
    QCOMPARE(inside("1"), QString("Cyc: Red | Steps: Red"));
    QCOMPARE(inside("2"), QString("Cyc: Red"));
    QCOMPARE(inside("3"), QString("Cyc: Red | Steps: Red"));
    QVERIFY(runs("cue 1, 2 swap"));
    QCOMPARE(inside("1"), QString("Cyc: Red"));
    QVERIFY(!run("cue 1 thru 3 swap").ok);
    QVERIFY(!run("swap").ok);
}

void ShowTreeCopy_Test::tabOffersTheSecondRound()
{
    ShowTreeController *st = m_doc->showTree();
    QVERIFY(st->setNumbering(m_ctx.production, Numbering::ShowPartIteration));
    m_ctx.cue = cue("1.0.1", "A", { { "Towers", "Blue" } });
    cue("2.0.1", "B", { });
    QVERIFY(st->setSectionName(m_ctx.list, st->sections(m_ctx.list).at(0), "Opener"));
    QVERIFY(st->setSectionName(m_ctx.list, st->sections(m_ctx.list).at(1), "Finale"));
    st->addHit(HitScope::Cue, m_ctx.cue, "Stab");
    QCOMPARE(next("copy song"), QStringList({ "Opener", "Finale", "to" }));
    QCOMPARE(next("copy song Opener"), QStringList({ "to" }));
    QCOMPARE(next("copy song Opener to"), QStringList({ "list", "Finale" }));
    QCOMPARE(next("copy song Opener to list"), QStringList());         // it is in the only one
    QCOMPARE(next("copy song Opener to Finale"), QStringList({ "anyway" }));
    QCOMPARE(next("copy times"), QStringList({ "1.0.1", "2.0.1", "to" }));
    QCOMPARE(next("copy times 1.0.1 to"), QStringList({ "2.0.1" }));
    QVERIFY(next("copy").contains("Stab") && next("copy hit").contains("Stab"));
    QVERIFY(next("copy Stab to").contains("2.0.1") && next("copy hit Stab to").contains("2.0.1"));
    QVERIFY(next("move").contains("layer"));
    QCOMPARE(next("move layer"), QStringList({ "Towers" }));
    QCOMPARE(next("move layer Towers to"), QStringList({ "2.0.1" }));
    QVERIFY(next("swap").contains("Towers") && next("swap").contains("2.0.1"));
    QCOMPARE(next("swap 1.0.1"), QStringList({ "2.0.1", "with" }));
    QCOMPARE(next("swap 1.0.1 2.0.1"), QStringList());
    QStringList n = next("swap Towers");
    QVERIFY(n.contains("Steps") && n.contains("with") && !n.contains("Towers"));
    n = next("swap Towers Steps");
    QVERIFY(n.contains("list") && n.contains("1.0.1") && n.contains("2.0.1"));
    QCOMPARE(next("dup"), QStringList({ "cue", "before", "after", "to", "1.0.1", "2.0.1" }));
    QCOMPARE(next("dup cue 1.0.1").value(0), QString("to"));
}

QTEST_MAIN(ShowTreeCopy_Test)
