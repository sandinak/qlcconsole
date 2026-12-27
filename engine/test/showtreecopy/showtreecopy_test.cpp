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
    QStringList out;
    if (!m_cmd->candidates(head, m_ctx, &out))
        return { "doesn't read" };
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
    QCOMPARE(r.message, QString("Not copied: nothing changed."));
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
    r = run("copy cue 1 thru 2 to 5");
    QVERIFY2(r.message.startsWith("One cue at a time"), qPrintable(r.message));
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
    // Into another list, where it doesn't track: said. Its hits and sub-cues too.
    st->addSubCue(m_ctx.cue, "Hit");
    m_ctx.cue = at("2")->id;
    r = run("copy cue 2 to 0.5");
    QVERIFY2(r.ok, qPrintable(r.message));
    QCOMPARE(r.message, QString::fromUtf8("✓ copied 2 B as new cue 0.5 — not its sub-cue; Towers only tracks into 2, "
                                          "so it isn't in the copy"));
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
    auto has = [](const QStringList &all, const QStringList &want) {
        for (const QString &w : want)
            if (!all.contains(w))
                return false;
        return true;
    };
    // The kinds, the layers of this cue (not every group), the cues.
    QStringList n = next("copy");
    QVERIFY(has(n, { "cue", "layer", "list", "production", "to", "from", "Towers", "Steps", "1", "2" }));
    QVERIFY(!n.contains("Cyc"));
    // After a layer: what it sets, and where to.
    QCOMPARE(next("copy Towers"), QStringList({ "to", "from", "colour", "dimmer" }));
    QCOMPARE(next("copy layer Steps"), QStringList({ "to", "from", "colour" }));
    QCOMPARE(next("copy Towers colour"), QStringList({ "to", "from", "dimmer" }));
    QCOMPARE(next("copy Towers from"), QStringList({ "1", "2" }));
    QCOMPARE(next("copy Cyc from 2"), QStringList({ "to" }));
    // Where: cues, and the other lights; a cue only goes to cues.
    n = next("copy Towers to");
    QVERIFY(has(n, { "1", "2", "Steps", "Cyc" }) && !n.contains("Towers"));
    QCOMPARE(next("copy cue 1 to"), QStringList({ "1", "2" }));
    QCOMPARE(next("copy cue 1"), QStringList({ "to", "1", "2" }));
    QCOMPARE(next("copy cue 1 to 2"), QStringList({ "thru", "1", "2", "anyway" }));
    QCOMPARE(next("copy cue 1 to 1 thru"), QStringList({ "1", "2" }));
    // Lists and productions by name, not onto themselves.
    QCOMPARE(next("copy list"), QStringList({ "to", "Act 1", "Act 2" }));
    QCOMPARE(next("copy list Act 1"), QStringList({ "to" }));
    QCOMPARE(next("copy list Act 1 to"), QStringList({ "production", "Act 2" }));
    QCOMPARE(next("copy list Act 1 to production"), QStringList({ "Fall", "Spring" }));
    QCOMPARE(next("copy production Fall to"), QStringList({ "Spring" }));
    QCOMPARE(next("copy Fall"), QStringList({ "to" }));
    // replace: what the list uses, then with, then its own kind.
    QCOMPARE(next("replace"), QStringList({ "Blue", "Full", "Red" }));
    QCOMPARE(next("replace Blue"), QStringList({ "with" }));
    QCOMPARE(next("replace Blue with"), QStringList({ "Navy", "Red" }));
    QCOMPARE(next("replace Blue with Navy"), QStringList({ "list", "1", "2" }));
    QCOMPARE(next("replace Blue with Navy 1"), QStringList({ "thru", "1", "2" }));
    // What Tab gives runs.
    QCOMPARE(m_cmd->complete("copy Tow", m_ctx), QString("copy Towers "));
    QCOMPARE(m_cmd->complete("copy Towers col", m_ctx), QString("copy Towers colour "));
    QCOMPARE(m_cmd->complete("replace Bl", m_ctx), QString("replace Blue "));
}

QTEST_MAIN(ShowTreeCopy_Test)
