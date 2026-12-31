/*
  Q Light Controller Plus - Unit test
  showreviewpanel_test.cpp

  The Review panel (docs/features/show-review.md), offscreen.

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
#include <QScopeGuard>
#include <QBuffer>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <functional>
#include <QComboBox>
#include <QTreeWidget>
#include <QPushButton>
#include <QLabel>

#include "showreviewpanel_test.h"
#include "../common/shotdark.h"
#include "showstatusdialog.h"
#include "showreviewpanel.h"
#include "showtreecontroller.h"
#include "monitorproperties.h"
#include "showtreeview.h"
#include "qlcpalette.h"
#include "programmercontroller.h"
#include "scenery.h"
#include "showreviewmarker.h"
#include "structurestudioview.h"
#include "stageplatform.h"
#include "contextmenus.h"
#include <QMenu>
#include <QDir>
#include <QToolTip>
#include <QScrollBar>
#include "app.h"
#include "qlcfixturemode.h"
#include "qlcfixturehead.h"
#include "qlcphysical.h"
#include "qlcfixturedef.h"
#include "showstatus.h"
#include "showreview.h"
#include "qlcchannel.h"
#include "deskrecord.h"
#include "outputrulekeeper.h"
#include "fixturerest.h"
#include <QSettings>
#include "fixture.h"
#include "fixturegroup.h"
#include "doc.h"
#include "inputoutputmap.h"
#include "universe.h"
#if defined(Q_OS_MACOS)
#include <mach/mach.h>
#endif
#if !defined(Q_OS_WIN)
#include <fcntl.h>
#endif
#include <QDir>

namespace
{
Fixture *dimmer(Doc *doc, const QString &name, quint32 address)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test");
    def->setModel("Lamp");
    def->setType(QLCFixtureDef::Dimmer);
    QLCChannel *ch = new QLCChannel();
    ch->setName("Dimmer");
    ch->setPreset(QLCChannel::IntensityDimmer);
    def->addChannel(ch);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("Mode");
    mode->insertChannel(ch, 0);
    QLCPhysical phy;
    phy.setPowerConsumption(500);
    mode->setPhysical(phy);
    def->addMode(mode);
    Fixture *fx = new Fixture(doc);
    fx->setName(name);
    fx->setFixtureDefinition(def, mode);
    fx->setAddress(address);
    doc->addFixture(fx);
    return fx;
}

/* A moving head whose definition says 0 for its lens and pan/tilt range. */
Fixture *zeroLensMover(Doc *doc, const QString &name, quint32 address)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Cheapo");
    def->setModel("Mini Spot 10W");
    def->setType(QLCFixtureDef::MovingHead);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("3ch");
    const char *nm[] = { "Pan", "Tilt", "Dimmer" };
    const QLCChannel::Group gp[] = { QLCChannel::Pan, QLCChannel::Tilt, QLCChannel::Intensity };
    QLCFixtureHead hd;
    for (int k = 0; k < 3; ++k)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(nm[k]);
        ch->setGroup(gp[k]);
        if (k < 2)
            ch->setControlByte(QLCChannel::MSB);
        def->addChannel(ch);
        mode->insertChannel(ch, quint32(k));
        hd.addChannel(quint32(k));
    }
    QLCPhysical ph;
    ph.setPowerConsumption(100);
    mode->setPhysical(ph);
    mode->insertHead(-1, hd);
    def->addMode(mode);
    Fixture *fx = new Fixture(doc);
    fx->setName(name);
    fx->setFixtureDefinition(def, mode);
    fx->setAddress(address);
    doc->addFixture(fx);
    return fx;
}

QTreeWidgetItem *rowOf(QTreeWidget *tree, const QString &check)
{
    QTreeWidgetItemIterator it(tree);
    while (*it)
    {
        if ((*it)->text(0) == check)
            return *it;
        ++it;
    }
    return nullptr;
}

int topCount(QTreeWidget *tree, const QString &prefix)
{
    for (int i = 0; i < tree->topLevelItemCount(); ++i)
        if (tree->topLevelItem(i)->text(0).startsWith(prefix))
            return tree->topLevelItem(i)->childCount();
    return -1;
}
}

void ShowReviewPanel_Test::initTestCase()
{
    QVERIFY(m_settings.isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settings.path());
}

void ShowReviewPanel_Test::init()
{
    m_doc = new Doc(this);
    // A blocker (an overlap) and a note (two names alike).
    dimmer(m_doc, "Lamp 1", 0);
    Fixture *b = dimmer(m_doc, "Lamp 2", 5);
    b->setAddress(0);
    b->setName("Lamp 1");
}

void ShowReviewPanel_Test::cleanup()
{
    for (const ShowStatus::Entry &e : ShowStatus::instance()->allEntries())
        ShowStatus::instance()->clearStatus(e.key);
    delete m_doc;
    m_doc = nullptr;
}

void ShowReviewPanel_Test::listsBySeverity()
{
    ShowReviewPanel panel(m_doc);
    QVERIFY(panel.summary()->text().contains("Not checked"));
    panel.recheck();
    QCOMPARE(topCount(panel.tree(), "Blockers"), 1);
    QVERIFY(topCount(panel.tree(), "Notes") >= 1);    // and "no output anywhere"
    QVERIFY(rowOf(panel.tree(), "PAT-01") != nullptr);
    QVERIFY(rowOf(panel.tree(), "FIX-14") != nullptr);
    QVERIFY(panel.summary()->text().contains("1 blocker(s) · "));
    // Why? is on the row: the check's title and paragraph.
    QVERIFY(rowOf(panel.tree(), "PAT-01")->toolTip(1).contains("fight"));
}

void ShowReviewPanel_Test::aZeroLensDefinitionIsOneNote()
{
    // Three fixtures on one 0-lens definition: one FIX-18 row, which can open the definition.
    Fixture *a = zeroLensMover(m_doc, "Mini 1", 20);
    for (quint32 i = 1; i < 3; ++i)
    {
        Fixture *b = new Fixture(m_doc);
        b->setName(QString("Mini %1").arg(i + 1));
        b->setFixtureDefinition(a->fixtureDef(), a->fixtureMode());
        b->setAddress(20 + 3 * i);
        QVERIFY(m_doc->addFixture(b));
    }
    if (!qEnvironmentVariable("QLC_ZEROLENS_SHOTS").isEmpty())
        shotUseDarkTheme();
    ShowReviewPanel panel(m_doc);
    panel.recheck();
    // (init()'s two lamps are definitions with no lens too: their own rows.)
    QTreeWidgetItem *row = nullptr;
    int rows = 0;
    QTreeWidgetItemIterator it(panel.tree());
    while (*it)
    {
        if ((*it)->text(1).startsWith("Cheapo Mini Spot 10W: no beam"))
        {
            ++rows;
            row = *it;
        }
        ++it;
    }
    QCOMPARE(rows, 1);
    QVERIFY(row->parent() != nullptr);
    QVERIFY2(row->parent()->text(0).startsWith("FIX-18"), qPrintable(row->parent()->text(0)));
    QVERIFY2(row->text(1).contains("Cheapo Mini Spot 10W: no beam angle and no pan/tilt range"),
             qPrintable(row->text(1)));

    const QString dir = qEnvironmentVariable("QLC_ZEROLENS_SHOTS");
    if (!dir.isEmpty())
    {
        QDir().mkpath(dir);
        const QList<QPair<QString, QSize>> sizes {
            { "1024x640", QSize(1024, 640) }, { "1280x800", QSize(1280, 800) },
            { "1920x1080", QSize(1920, 1080) } };
        for (const auto &sz : sizes)
        {
            panel.resize(sz.second);
            panel.show();
            QTest::qWait(60);
            QVERIFY(panel.grab().save(QStringLiteral("%1/after-showreview-%2.png").arg(dir, sz.first)));
        }
    }
}

void ShowReviewPanel_Test::acceptAndReopen()
{
    ShowReviewPanel panel(m_doc);
    panel.recheck();
    QVERIFY(panel.selectCheck("PAT-01"));
    QVERIFY(panel.acceptButton()->isEnabled());
    QVERIFY(!panel.reopenButton()->isEnabled());
    QVERIFY(!panel.acceptSelected("  ", "Ava"));            // a note is required
    QVERIFY(panel.acceptSelected("Doubled lamp on purpose", "Ava R."));
    QCOMPARE(m_doc->showReview()->acceptances().count(), 1);
    QCOMPARE(m_doc->showReview()->acceptances().first().by, QStringLiteral("Ava R."));
    // Gone from Open, there under Accepted with its note.
    QVERIFY(rowOf(panel.tree(), "PAT-01") == nullptr);
    panel.setFilter(ShowReviewPanel::AcceptedOnly);
    QTreeWidgetItem *row = rowOf(panel.tree(), "PAT-01");
    QVERIFY(row != nullptr);
    QVERIFY(row->text(1).contains("Doubled lamp on purpose"));
    QVERIFY(row->text(1).contains("Ava R."));
    QVERIFY(panel.summary()->text().contains("1 marked Not a Problem"));
    QVERIFY(panel.selectCheck("PAT-01"));
    QVERIFY(panel.reopenButton()->isEnabled());
    QVERIFY(panel.reopenSelected());
    QVERIFY(m_doc->showReview()->acceptances().isEmpty());
}

void ShowReviewPanel_Test::fadesOfAReusableChangeOnlyOnFix()
{
    ShowTreeController *st = m_doc->showTree();
    FixtureGroup *wash = new FixtureGroup(m_doc);
    wash->setName("Wash");
    QVERIFY(m_doc->addFixtureGroup(wash));
    QLCPalette *pulse = new QLCPalette(QLCPalette::Effect, m_doc);
    pulse->setName("Pulse");
    m_doc->addPalette(pulse);
    const quint32 lid = st->addCueList(st->addProduction("Show"), "Main");
    const quint32 c1 = st->addCue(lid, -1, "One");
    const quint32 c2 = st->addCue(lid, 0, "Two");
    ShowTree::Target t;
    t.groups << wash->id();
    const quint32 l1 = st->addLayer(c1, t);
    ShowTree::Look fx = st->lookForPalette(pulse->id());
    fx.fadeIn = 3000;
    QVERIFY(st->setLayerLook(c1, l1, fx));
    const quint32 rid = st->makeLayerReusable(c1, l1, "Back Wash");
    const quint32 l2 = st->insertReusableLayer(c2, rid);
    QVERIFY(l2 != ShowTree::invalidId());
    // As a show saved before 0.4.12 has it: the second use's fade its own.
    QBuffer buffer;
    buffer.open(QIODevice::WriteOnly | QIODevice::Text);
    QXmlStreamWriter w(&buffer);
    st->saveXML(&w);
    buffer.close();
    QByteArray xml = buffer.data();
    const int at = xml.indexOf(QStringLiteral("<Layer ID=\"%1\"").arg(l2).toUtf8());
    const QByteArray was("FadeIn=\"3000\"");
    const int fade = xml.indexOf(was, at);
    QVERIFY(at >= 0 && fade > at);
    xml.replace(fade, was.size(), "FadeIn=\"4000\"");
    QXmlStreamReader rd(xml);
    rd.readNextStartElement();
    QVERIFY(st->loadXML(rd));
    QVERIFY(!st->reusableFadesShared(rid));

    QStringList jumped;
    QVariantList handed;
    ShowReviewPanel::setJumper([&](QWidget *, const QString &jump, const QVariantList &data) {
        jumped << jump;
        handed = data;
        return true;
    });
    ShowReviewPanel panel(m_doc);
    panel.recheck();
    QTreeWidgetItem *row = rowOf(panel.tree(), "CUE-18");
    QVERIFY(row != nullptr);
    QVERIFY(panel.selectCheck("CUE-18"));
    const ReviewFinding f = panel.selectedFindings().first();
    // The row: the first use's cue, and nothing changed.
    emit panel.tree()->itemDoubleClicked(row, 1);
    QCOMPARE(jumped, QStringList() << "cue");
    QCOMPARE(handed.first().toUInt(), c1);
    panel.show();
    panel.activateWindow();
    panel.tree()->setFocus();
    QVERIFY(QTest::qWaitForWindowActive(&panel));
    QTest::keyClick(panel.tree(), Qt::Key_Return);
    QTRY_COMPARE(jumped.count(), 2);
    QVERIFY(ShowReviewPanel::runJump(&panel, f.jump, f.jumpData));     // a mark's Show Me, Go to the Place
    QVERIFY(!st->reusableFadesShared(rid));
    // Fix All Safe changes no cue.
    panel.fixAllSafe();
    QVERIFY(!st->reusableFadesShared(rid));
    // Fix does, and says what it did; one step of the Show Tree's undo.
    QVERIFY(panel.selectCheck("CUE-18"));
    QCOMPARE(panel.fixButton()->text(), QStringLiteral("Fix"));
    panel.fixButton()->click();
    QVERIFY(st->reusableFadesShared(rid));
    QCOMPARE(st->cue(c2)->layer(l2)->look(fx.key)->fadeIn, 3000);
    QVERIFY2(panel.said().contains("Back Wash") && panel.said().contains("One"), qPrintable(panel.said()));
    QVERIFY(rowOf(panel.tree(), "CUE-18") == nullptr);
    QVERIFY(st->undo());
    QCOMPARE(st->cue(c2)->layer(l2)->look(fx.key)->fadeIn, 4000);
    ShowReviewPanel::setJumper(ShowReviewPanel::Jumper());
}

void ShowReviewPanel_Test::aFixIsNamedForWhatItDoes()
{
    ShowStatus *status = ShowStatus::instance();
    const QString had = status->actionLabel("fixtures.duplicates");
    if (had.isEmpty())
        status->setAction("fixtures.duplicates", "Number Them", [](QWidget *, const QVariantList &) {});
    ShowReviewPanel panel(m_doc);
    panel.recheck();
    QVERIFY(panel.selectCheck("FIX-14"));
    QMenu *menu = panel.buildRowMenu(&panel);
    QCOMPARE(menu->findChild<QAction *>("reviewRowFix")->text(), status->actionLabel("fixtures.duplicates"));
    delete menu;
    QVERIFY(panel.fixButton()->toolTip().contains(status->actionLabel("fixtures.duplicates")));
    // On a warning's mark too: "Show Me" never changes the show.
    QMenu mark;
    {
        ContextMenu cm(&mark);
        ShowReviewMarker::fillMenu(cm, m_doc, panel.selectedFindings(), &panel);
    }
    QVERIFY(mark.findChild<QAction *>("reviewShowMe") != nullptr);
    QCOMPARE(mark.findChild<QAction *>("reviewShowMe")->text(), status->actionLabel("fixtures.duplicates"));
    if (had.isEmpty())
        status->setAction("fixtures.duplicates", QString(), ShowStatus::Action());

    // Nothing to run for this one: the Fixtures tab, and not the light whose id it is.
    QString jump;
    QVariantList handed;
    ShowReviewPanel::setJumper([&](QWidget *, const QString &to, const QVariantList &data) {
        jump = to;
        handed = data;
        return true;
    });
    QVERIFY(ShowReviewPanel::runJump(&panel, "status:nobody.fixes.this", QVariantList() << m_doc->fixtures().first()->id()));
    QCOMPARE(jump, QStringLiteral("fixtures"));
    QVERIFY(handed.isEmpty());
    ShowReviewPanel::setJumper(ShowReviewPanel::Jumper());
}

void ShowReviewPanel_Test::filters()
{
    ShowReviewPanel panel(m_doc);
    panel.recheck();
    QVERIFY(panel.selectCheck("FIX-14"));
    QVERIFY(panel.acceptSelected("Fine", "Ava"));
    panel.setFilter(ShowReviewPanel::OpenOnly);
    QVERIFY(rowOf(panel.tree(), "FIX-14") == nullptr);
    QVERIFY(rowOf(panel.tree(), "PAT-01") != nullptr);
    panel.setFilter(ShowReviewPanel::All);
    QVERIFY(rowOf(panel.tree(), "FIX-14") != nullptr);
    QVERIFY(rowOf(panel.tree(), "PAT-01") != nullptr);
    panel.setSearch("share");
    QVERIFY(rowOf(panel.tree(), "FIX-14") == nullptr);
    QVERIFY(rowOf(panel.tree(), "PAT-01") != nullptr);
}

void ShowReviewPanel_Test::howToFixShownUnderTheFinding()
{
    ShowReviewPanel panel(m_doc);
    panel.recheck();
    QTreeWidgetItem *row = rowOf(panel.tree(), "PAT-01");
    QVERIFY(row != nullptr);
    QVERIFY2(row->text(1).contains("How to fix:"), qPrintable(row->text(1)));
    QVERIFY(row->text(1).contains("free address"));
    // A button only where one click fixes it: anywhere else a double-click on the row goes there.
    QWidget *w = panel.tree()->itemWidget(row, 2);
    QVERIFY(w != nullptr);
    QCOMPARE(qobject_cast<QPushButton *>(w)->text(), QStringLiteral("Fix"));
    QTreeWidgetItem *dup = rowOf(panel.tree(), "FIX-14");
    QVERIFY(dup != nullptr);
    QVERIFY(panel.tree()->itemWidget(dup, 2) == nullptr);
}

/* PAT-01: the later fixture moves to the first free fit; one undo step. */
void ShowReviewPanel_Test::oneClickFixResolvesAndUndoes()
{
    ShowReviewPanel panel(m_doc);
    panel.recheck();
    QVERIFY(panel.selectCheck("PAT-01"));
    QCOMPARE(panel.selectedFindings().first().fixKind, ReviewFinding::OneClick);
    QCOMPARE(panel.fixButton()->text(), QStringLiteral("Fix"));
    panel.fixButton()->click();
    QVERIFY2(panel.said().contains("Moved"), qPrintable(panel.said()));
    QVERIFY(rowOf(panel.tree(), "PAT-01") == nullptr);
    QVERIFY(panel.summary()->text().contains("Moved"));
    QVERIFY(panel.undoLast());
    QVERIFY(rowOf(panel.tree(), "PAT-01") != nullptr);
}

void ShowReviewPanel_Test::oneClickWaitsForDesignInOperate()
{
    m_doc->setMode(Doc::Operate);
    ShowReviewPanel panel(m_doc);
    panel.recheck();
    QVERIFY(panel.selectCheck("PAT-01"));
    panel.fixButton()->click();
    QVERIFY2(panel.said().contains("Design"), qPrintable(panel.said()));
    QVERIFY(rowOf(panel.tree(), "PAT-01") != nullptr);
    m_doc->setMode(Doc::Design);
}

void ShowReviewPanel_Test::fix29MovesAnOldHazardType()
{
    // Two CO2 jets of one type (each its own copy of the definition, as a
    // .qlcc gives them), guessed a Burst from their model's name.
    QList<Fixture *> jets;
    for (int i = 0; i < 2; ++i)
    {
        QLCFixtureDef *def = new QLCFixtureDef();
        def->setManufacturer("Test");
        def->setModel("CO2 Jet");
        def->setType(QLCFixtureDef::Effect);
        QLCChannel *ch = new QLCChannel();
        ch->setName("Fire");
        ch->setGroup(QLCChannel::Intensity);
        def->addChannel(ch);
        QLCFixtureMode *mode = new QLCFixtureMode(def);
        mode->setName("1ch");
        mode->insertChannel(ch, 0);
        def->addMode(mode);
        Fixture *fx = new Fixture(m_doc);
        fx->setName(QStringLiteral("DS jet %1").arg(i + 1));
        fx->setFixtureDefinition(def, mode);
        fx->setAddress(200 + quint32(i) * 2);
        QVERIFY(m_doc->addFixture(fx));
        jets << fx;
    }
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    k->rebuild();
    QCOMPARE(FixtureRest::behaviour(jets.at(0)), Fixture::HazardBurstBehaviour);
    QVERIFY(!k->hazardTypeOf(jets.at(0)));

    // Guessed, and no row: nothing to move, and FIX-23 only says what it is.
    for (const ReviewFinding &g : m_doc->showReview()->run().findings)
    {
        QVERIFY(g.check != QLatin1String("FIX-29"));
        if (g.check == QLatin1String("FIX-23"))
            QCOMPARE(ShowReview::fixKind(g), ReviewFinding::GoThere);
    }
    // An older show's row.
    OutputRuleKeeper::HazardType row = OutputRuleKeeper::newTypeFor(jets.at(0));
    row.limitMs = 1500;
    row.notes = QStringLiteral("Permit 12");
    QVERIFY(k->setHazardTypes({ row }, k->hazardTypesGeneration()));
    ShowReviewPanel panel(m_doc);
    panel.recheck();
    QVERIFY(panel.selectCheck("FIX-29"));
    const ReviewFinding f = panel.selectedFindings().first();
    QCOMPARE(f.fixKind, ReviewFinding::OneClick);
    QVERIFY2(f.message.contains("1.5") && f.message.contains("Permit 12") && f.message.contains("2 fixture"),
             qPrintable(f.message));
    panel.fixButton()->click();
    QVERIFY2(panel.said().contains("now on its fixtures"), qPrintable(panel.said()));
    QVERIFY(k->hazardTypes().isEmpty());
    for (Fixture *jet : jets)
    {
        QCOMPARE(k->effectiveLimitMs(jet), 1500u);
        QCOMPARE(jet->hazardNotes(), row.notes);
        QCOMPARE(FixtureRest::behaviour(jet), Fixture::HazardBurstBehaviour);
    }
    // Undone: the row is back; what the jets were given they keep.
    QVERIFY(panel.undoLast());
    QCOMPARE(k->hazardTypes().size(), 1);
    QCOMPARE(k->effectiveLimitMs(jets.at(0)), 1500u);
}

void ShowReviewPanel_Test::fixAllSafeNeverTouchesAHazard()
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test");
    def->setModel("CO2 Jet");
    def->setType(QLCFixtureDef::Effect);
    QLCChannel *ch = new QLCChannel();
    ch->setName("Fire");
    ch->setGroup(QLCChannel::Intensity);
    def->addChannel(ch);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("1ch");
    mode->insertChannel(ch, 0);
    def->addMode(mode);
    Fixture *jet = new Fixture(m_doc);
    jet->setName("DS jet");
    jet->setFixtureDefinition(def, mode);
    jet->setAddress(200);
    QVERIFY(m_doc->addFixture(jet));
    OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    k->rebuild();
    QVERIFY(k->setHazardTypes({ OutputRuleKeeper::newTypeFor(jet) }, k->hazardTypesGeneration()));
    ShowReviewPanel panel(m_doc);
    panel.recheck();
    // FIX-29 is a one-click Fix for its own row...
    QVERIFY(panel.selectCheck("FIX-29"));
    QCOMPARE(panel.selectedFindings().first().fixKind, ReviewFinding::OneClick);
    QVERIFY(ShowReview::isSafetyFix(QStringLiteral("FIX-29")));
    // ...but Fix All Safe fixes only the patch clash (init's), never the hazard.
    QCOMPARE(panel.safeCount(), 1);
    QCOMPARE(panel.fixAllSafe(), 1);
    QCOMPARE(k->hazardTypes().size(), 1);
    // A Fix over several rows (the clash back, and the hazard) leaves the hazard too.
    QVERIFY(panel.undoLast());
    panel.recheck();
    panel.tree()->clearSelection();
    QVERIFY(panel.selectCheck("FIX-29"));
    QTreeWidgetItem *pat = rowOf(panel.tree(), "PAT-01");
    QVERIFY(pat != nullptr);
    pat->setSelected(true);
    QCOMPARE(panel.tree()->selectedItems().count(), 2);
    panel.fixButton()->click();
    QCOMPARE(k->hazardTypes().size(), 1);
}

void ShowReviewPanel_Test::goThereSelectsAndRowMenuOffersTheFix()
{
    QString jumped;
    ShowReviewPanel::setJumper([&jumped](QWidget *, const QString &jump, const QVariantList &) {
        jumped = jump;
        return true;
    });
    Fixture *u = dimmer(m_doc, "Spare", 100);
    QVERIFY(m_doc->unpatchFixture(u->id()));
    ShowReviewPanel panel(m_doc);
    panel.recheck();
    QTreeWidgetItem *row = rowOf(panel.tree(), "PAT-03");
    QVERIFY(row != nullptr);
    QVERIFY(panel.tree()->itemWidget(row, 2) == nullptr);       // no Go There button: the row is one
    QVERIFY(panel.selectCheck("PAT-03"));
    emit panel.tree()->itemDoubleClicked(row, 1);
    QVERIFY(!jumped.isEmpty());
    // The keyboard's way: Return on the row.
    jumped.clear();
    panel.show();
    panel.activateWindow();
    panel.tree()->setFocus();
    QVERIFY(QTest::qWaitForWindowActive(&panel));
    QTest::keyClick(panel.tree(), Qt::Key_Return);
    QTRY_VERIFY(!jumped.isEmpty());
    QCOMPARE(panel.selectedFindings().count(), 1);
    QCOMPARE(panel.selectedFindings().first().check, QStringLiteral("PAT-03"));
    // The right-click menu: the fix, How to Fix, Copy, and the answers.
    QMenu *menu = panel.buildRowMenu(&panel);
    QVERIFY(menu->findChild<QAction *>("reviewRowFix") != nullptr);
    QCOMPARE(menu->findChild<QAction *>("reviewRowFix")->text(), QStringLiteral("Go There"));
    QVERIFY(menu->findChild<QAction *>("reviewRowHow") != nullptr);
    QVERIFY(menu->findChild<QAction *>("reviewRowCopy") != nullptr);
    delete menu;
    ShowReviewPanel::setJumper(ShowReviewPanel::Jumper());
}

/* Fix All Safe fixes the one-click findings, one undo step; Go There and
   manual rows stay open. */
void ShowReviewPanel_Test::fixAllSafeSkipsTheRest()
{
    ShowReviewPanel panel(m_doc);
    panel.recheck();
    QCOMPARE(panel.safeCount(), 1);
    QVERIFY(!panel.fixAllButton()->isHidden() || !panel.isVisible());
    QCOMPARE(panel.fixAllSafe(), 1);
    QVERIFY(rowOf(panel.tree(), "PAT-01") == nullptr);
    QVERIFY(rowOf(panel.tree(), "FIX-14") != nullptr);      // a Go There row: left alone
    QCOMPARE(panel.safeCount(), 0);
    QVERIFY(panel.undoLast());
    QVERIFY(rowOf(panel.tree(), "PAT-01") != nullptr);
}

void ShowReviewPanel_Test::fixGoesToThePlace()
{
    QStringList ran;
    ShowStatus::instance()->setAction("fixtures.duplicates", "Number Them",
        [&ran](QWidget *, const QVariantList &items) { ran << items.first().toString(); });
    QString jumped;
    ShowReviewPanel::setJumper([&jumped](QWidget *, const QString &jump, const QVariantList &) {
        jumped = jump;
        return true;
    });
    ShowReviewPanel panel(m_doc);
    panel.recheck();
    QVERIFY(panel.selectCheck("FIX-14"));
    QVERIFY(panel.fixButton()->isEnabled());
    QVERIFY(panel.fixSelected());
    QCOMPARE(ran, QStringList() << "Lamp 1");              // the footer's own fix

    // A place that is gone (wfaudit 2026-11-03): Fix ▸ says so, never nothing.
    ShowReviewPanel::setJumper([](QWidget *, const QString &, const QVariantList &) { return false; });
    Fixture *spare = dimmer(m_doc, "Spare", 100);
    QVERIFY(m_doc->unpatchFixture(spare->id()));
    panel.recheck();
    QVERIFY(panel.selectCheck("PAT-03"));
    QVERIFY(!panel.fixSelected());
    panel.fixButton()->click();
    QVERIFY2(panel.summary()->text().contains("Couldn't go there"), qPrintable(panel.summary()->text()));
    ShowReviewPanel::setJumper(ShowReviewPanel::Jumper());
}

/* Several rows selected: Fix does every one that fixes in place (here the
   footer's own fixes) in one go, and says how many want a visit. */
void ShowReviewPanel_Test::fixSeveralAtOnce()
{
    // Static: the footer keeps its actions after the test (no way to clear one).
    static QStringList ran;
    ran.clear();
    ShowStatus::instance()->setAction("fixtures.duplicates", "Number Them",
        [](QWidget *, const QVariantList &) { ran << "number"; });
    ShowStatus::instance()->setAction("universes.nooutput", "Give It One",
        [](QWidget *, const QVariantList &) { ran << "output"; });
    int visits = 0;
    ShowReviewPanel::setJumper([&visits](QWidget *, const QString &, const QVariantList &) {
        ++visits;
        return true;
    });
    Fixture *spare = dimmer(m_doc, "Spare", 100);
    QVERIFY(m_doc->unpatchFixture(spare->id()));
    ShowReviewPanel panel(m_doc);
    panel.recheck();
    panel.tree()->clearSelection();
    for (const char *check : { "FIX-14", "PAT-06", "PAT-03" })
    {
        QTreeWidgetItem *row = rowOf(panel.tree(), check);
        QVERIFY2(row != nullptr, check);
        row->setSelected(true);
    }
    QCOMPARE(panel.directFixCount(), 2);
    QVERIFY(panel.fixButton()->isEnabled());
    QCOMPARE(panel.fixButton()->text(), QStringLiteral("Fix Selected (2)"));
    panel.fixButton()->click();
    QCOMPARE(ran, QStringList() << "number" << "output");
    QCOMPARE(visits, 0);                    // the overlap's place is not gone to
    QCOMPARE(panel.fixedCount(), 2);
    QCOMPARE(panel.leftCount(), 1);
    QVERIFY2(panel.summary()->text().contains("1 more need you at their place"), qPrintable(panel.summary()->text()));
    ShowReviewPanel::setJumper(ShowReviewPanel::Jumper());
}

/* PWR-11 is found per cue AND zone, so a batch can hold two cuts for one
   head. The beam needs the worst of them taped off once: added up, twice as
   much of the light was cut away as the spill needed. */
void ShowReviewPanel_Test::oneHeadsCutIsTapedOffOnce()
{
    ShowReviewPanel panel(m_doc);
    QVERIFY(!m_doc->fixtures().isEmpty());
    const quint32 fid = m_doc->fixtures().first()->id();
    MonitorProperties *mp = m_doc->monitorProperties();
    FixtureRigProps rp = mp->fixtureRigProps(fid);
    rp.maskBottom = 0.0f;
    mp->setFixtureRigProps(fid, rp);

    // Cue 3 wants 12 degrees off, cue 7 wants 18: 18 is taped off, once.
    panel.applyCuts({ QVariantList{ fid, 12.0 }, QVariantList{ fid, 18.0 } });
    QCOMPARE(qRound(mp->fixtureRigProps(fid).maskBottom), 18);

    // One finding on its own is unchanged: its cut goes on top of what is there.
    panel.applyCut(QVariantList{ fid, 4.0 });
    QCOMPARE(qRound(mp->fixtureRigProps(fid).maskBottom), 22);
}

void ShowReviewPanel_Test::footerEntriesFoldIn()
{
    ShowReviewPanel panel(m_doc);
    panel.recheck();
    QVERIFY(rowOf(panel.tree(), "FIX-03") == nullptr);
    // Definitions no light of the show uses are the footer's alone: every
    // design entry has a check of its own now, and FIX-03 finds none in use.
    ShowStatus::instance()->setStatus("definitions.outofdate", ShowStatus::Warning,
                                      "2 fixture definitions are out of date");
    QVERIFY(rowOf(panel.tree(), "FIX-03") == nullptr);
    // A runtime one stays the footer's.
    ShowStatus::instance()->setStatus("outputs.problems", ShowStatus::Warning, "Node not answering");
    QTreeWidgetItemIterator it(panel.tree());
    while (*it)
    {
        QVERIFY(!(*it)->text(1).contains("Node not answering"));
        ++it;
    }
    // A footer entry a check reads is not listed twice.
    ShowStatus::instance()->setStatus("fixtures.clash", ShowStatus::Warning, "1 fixture clashes");
    int pat01 = 0;
    QTreeWidgetItemIterator again(panel.tree());
    while (*again)
    {
        if ((*again)->text(0) == "PAT-01")
            ++pat01;
        ++again;
    }
    QCOMPARE(pat01, 1);
}

void ShowReviewPanel_Test::readinessDialogLeadsHere()
{
    ShowStatus::instance()->setStatus("fixtures.clash", ShowStatus::Warning, "1 fixture clashes");
    ShowStatus::instance()->setStatus("outputs.problems", ShowStatus::Warning, "Node not answering");
    QWidget host;
    ShowReviewPanel::setShared(m_doc, &host);
    ShowStatusDialog dlg;
    bool sawId = false, sawRuntime = false;
    for (int i = 0; i < dlg.tree()->topLevelItemCount(); ++i)
    {
        const QString t = dlg.tree()->topLevelItem(i)->text(0);
        sawId = sawId || t == QStringLiteral("PAT-01 · 1 fixture clashes");
        sawRuntime = sawRuntime || t == QStringLiteral("Node not answering");
    }
    QVERIFY(sawId);
    QVERIFY(sawRuntime);
    QPushButton *review = dlg.findChild<QPushButton *>("showStatusReview");
    QVERIFY(review != nullptr);
    review->click();
    QVERIFY(ShowReviewPanel::shared() != nullptr);
    QVERIFY(ShowReviewPanel::shared()->isVisible());
    QVERIFY(m_doc->showReview()->lastResult().ran);         // opened: checked
    ShowReviewPanel::shared()->close();
    ShowReviewPanel::setShared(nullptr, nullptr);
}

void ShowReviewPanel_Test::openingHoldsNoDescriptorsOrThreads()
{
#if defined(Q_OS_WIN)
    QSKIP("POSIX descriptors");
#else
    auto descriptors = []() {
        int n = 0;
        for (int fd = 0; fd < 4096; fd++)
            if (fcntl(fd, F_GETFD) != -1)
                n++;
        return n;
    };
    auto threads = []() {
#if defined(Q_OS_MACOS)
        thread_act_array_t list;
        mach_msg_type_number_t count = 0;
        if (task_threads(mach_task_self(), &list, &count) != KERN_SUCCESS)
            return -1;
        for (mach_msg_type_number_t i = 0; i < count; i++)
            mach_port_deallocate(mach_task_self(), list[i]);
        vm_deallocate(mach_task_self(), vm_address_t(list), count * sizeof(thread_act_t));
        return int(count);
#else
        return int(QDir(QStringLiteral("/proc/self/task")).entryList(QDir::Dirs | QDir::NoDotAndDotDot).count());
#endif
    };

    InputOutputMap *iom = m_doc->inputOutputMap();
    while (iom->universesCount() < 79)
        QVERIFY(iom->addUniverse());
    const int beforeStart = descriptors();
    iom->startUniverses();
    QTRY_VERIFY([&]() { for (Universe *u : iom->universes()) if (!u->isRunning()) return false; return true; }());
    QVERIFY2(descriptors() - beforeStart <= 4, "the universe threads hold no descriptors");

    QWidget host;
    ShowReviewPanel::setShared(m_doc, &host);
    auto openAndClose = [&]() {
        ShowReviewPanel *panel = ShowReviewPanel::openShared();
        QVERIFY(panel != nullptr);
        m_doc->showReview()->run();                 // and Re-check, each time
        QVERIFY(m_doc->showReview()->lastResult().ran);
        QCoreApplication::processEvents();
        panel->close();                             // WA_DeleteOnClose
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QCoreApplication::processEvents();
    };
    openAndClose();                                 // the first one warms Qt's caches
    const int fds = descriptors(), thr = threads();
    for (int i = 0; i < 3; i++)
        openAndClose();
    ShowReviewPanel::setShared(nullptr, nullptr);
    QVERIFY2(descriptors() <= fds + 2, qPrintable(QString("descriptors %1 -> %2").arg(fds).arg(descriptors())));
    QVERIFY2(threads() <= thr + 2, qPrintable(QString("threads %1 -> %2").arg(thr).arg(threads())));
#endif
}

namespace
{
/* A cyc 10 m wide at y = 2 m, a front light 10 m downstage of it at 6 m,
   thrown upstage 20 degrees down -- its light carries on to the cyc -- and
   a list of two cues, the light up in both. Returns the cue ids. */
QList<quint32> backwashShow(Doc *doc, Fixture **lightOut)
{
    MonitorProperties *mp = doc->monitorProperties();
    mp->setGridSize(QVector3D(10, 3, 14));
    Scenery *cyc = mp->addScenery();
    cyc->setName("Cyc");
    cyc->setOriginX(5.0f);
    cyc->setOriginY(2.0f);
    Fixture *front = dimmer(doc, "Front 1", 20);
    FixturePreviewItem item;
    item.m_baseItem.m_position = QVector3D(5000.0f, 12000.0f, 6.0f);
    mp->setFixtureProperties(front->id(), item);
    FixtureRigProps rp = mp->fixtureRigProps(front->id());
    rp.fixedAim = true;
    rp.panZeroDir = 180;
    rp.aimDown = 20;
    mp->setFixtureRigProps(front->id(), rp);
    QLCPalette *full = new QLCPalette(QLCPalette::Dimmer, doc);
    full->setValue(255);
    full->setName("Full");
    doc->addPalette(full);
    ShowTreeController *st = doc->showTree();
    const quint32 lid = st->addCueList(st->addProduction("Show"), "Act 1");
    QList<quint32> cues { st->addCue(lid, -1, "One") };
    cues << st->addCue(lid, 0, "Two");
    for (quint32 c : cues)
    {
        ShowTree::Target t;
        t.fixtures = { front->id() };
        const quint32 layer = st->addLayer(c, t);
        ShowTree::Look d;
        d.key = ShowTree::KeyDimmer;
        d.palettes = { full->id() };
        st->setLayerLook(c, layer, d);
    }
    if (lightOut != nullptr)
        *lightOut = front;
    return cues;
}
}

void ShowReviewPanel_Test::iMeantItFromTheRow()
{
    Fixture *front = nullptr;
    const QList<quint32> cues = backwashShow(m_doc, &front);
    ShowReviewPanel panel(m_doc);
    panel.recheck();
    QTreeWidgetItem *row = rowOf(panel.tree(), "PWR-12");
    QVERIFY(row != nullptr);
    QVERIFY(row->text(1).contains("Front 1"));
    panel.tree()->clearSelection();
    row->setSelected(true);
    QCOMPARE(panel.acceptButton()->text(), QStringLiteral("I Meant It"));
    QCOMPARE(panel.fixButton()->text(), QStringLiteral("Show Me ▸"));
    // Show Me: the layer that lights it in its first cue.
    QString jump;
    QVariantList data;
    ShowReviewPanel::setJumper([&](QWidget *, const QString &j, const QVariantList &d) {
        jump = j;
        data = d;
        return true;
    });
    QVERIFY(panel.fixSelected());
    QCOMPARE(jump, QStringLiteral("cue"));
    QCOMPARE(data.first().toUInt(), m_doc->showTree()->cue(cues.first())->layers.first().id);
    ShowReviewPanel::setJumper(ShowReviewPanel::Jumper());
    // I Meant It: no note asked; the row goes to Accepted.
    panel.acceptButton()->click();
    QCOMPARE(m_doc->showTree()->cue(cues.first())->layers.first().meantOnScenery,
             QList<quint32>() << front->id());
    panel.setFilter(ShowReviewPanel::OpenOnly);
    QVERIFY(rowOf(panel.tree(), "PWR-12") == nullptr);
    panel.setFilter(ShowReviewPanel::AcceptedOnly);
    row = rowOf(panel.tree(), "PWR-12");
    QVERIFY(row != nullptr);
    QVERIFY(row->text(1).contains("I meant it"));
    row->setSelected(true);
    QCOMPARE(panel.reopenButton()->text(), QStringLiteral("Not Meant"));
    panel.reopenButton()->click();
    QVERIFY(m_doc->showTree()->cue(cues.first())->layers.first().meantOnScenery.isEmpty());
    panel.setFilter(ShowReviewPanel::OpenOnly);
    QVERIFY(rowOf(panel.tree(), "PWR-12") != nullptr);
    // Other rows say Not a Problem… and Reopen.
    row = rowOf(panel.tree(), "PAT-01");
    QVERIFY(row != nullptr);
    panel.tree()->clearSelection();
    row->setSelected(true);
    QCOMPARE(panel.acceptButton()->text(), QStringLiteral("Not a Problem…"));
    QCOMPARE(panel.fixButton()->text(), QStringLiteral("Fix"));      // PAT-01 is a one-click fix
}

void ShowReviewPanel_Test::showTreeMarksBreachingCues()
{
    const QList<quint32> cues = backwashShow(m_doc, nullptr);
    ShowTreeView view(nullptr, m_doc);
    m_doc->showReview()->run();
    auto rowOfCue = [&view](quint32 id) -> QTreeWidgetItem * {
        for (QTreeWidgetItemIterator it(view.tree()); *it; ++it)
            if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::CueNode
                && (*it)->data(0, ShowTreeView::IdRole).toUInt() == id)
                return *it;
        return nullptr;
    };
    // Both cues the light lands in are marked, the fixture named.
    for (quint32 c : cues)
    {
        QTreeWidgetItem *item = rowOfCue(c);
        QVERIFY(item != nullptr);
        QVERIFY(item->text(ShowTreeView::FlagsCol).contains(QStringLiteral("⚠ cyc")));
        QVERIFY(item->toolTip(ShowTreeView::FlagsCol).contains("Front 1"));
        QVERIFY(item->toolTip(ShowTreeView::FlagsCol).contains("not marked as meant"));
        QVERIFY(!view.backwashFindingKey(c).isEmpty());
    }
    // A click on the mark opens Show Review on that row.
    ShowReviewPanel::setShared(m_doc, nullptr);
    QVERIFY(view.openBackwashFinding(cues.last()));
    ShowReviewPanel *panel = ShowReviewPanel::shared();
    QVERIFY(panel != nullptr);
    QCOMPARE(panel->selectedFindings().count(), 1);
    QCOMPARE(panel->selectedFindings().first().check, QStringLiteral("PWR-12"));
    // I meant it: the marks go, the rebuilt tree stays clean.
    QVERIFY(ShowReview::setLightMeant(m_doc, panel->selectedFindings().first(), true));
    m_doc->showReview()->run();
    for (quint32 c : cues)
    {
        QTreeWidgetItem *item = rowOfCue(c);
        QVERIFY(item != nullptr);
        QVERIFY(!item->text(ShowTreeView::FlagsCol).contains(QStringLiteral("⚠ cyc")));
        // Meant: green "cyc ✓" in the cue it starts in, nothing in the cues it carries on into.
        if (c == cues.first())
            QVERIFY(item->text(ShowTreeView::FlagsCol).contains(QStringLiteral("cyc ✓")));
        else
            QVERIFY(view.backwashFindingKey(c).isEmpty());
    }
    // Taken back from the layer: marked again.
    QVERIFY(ShowReview::clearLayerMeant(m_doc, cues.first(),
                                        m_doc->showTree()->cue(cues.first())->layers.first().id));
    m_doc->showReview()->run();
    QVERIFY(rowOfCue(cues.first())->text(ShowTreeView::FlagsCol).contains(QStringLiteral("⚠ cyc")));
    delete panel;
    ShowReviewPanel::setShared(nullptr, nullptr);
}

void ShowReviewPanel_Test::thisComputerSection()
{
    QSettings().remove(DeskRecord::settingsGroup());
    auto unset = qScopeGuard([]() { QSettings().remove(DeskRecord::settingsGroup()); });
    auto section = [](QTreeWidget *tree) -> QTreeWidgetItem * {
        for (int i = 0; i < tree->topLevelItemCount(); ++i)
            if (tree->topLevelItem(i)->text(0).startsWith("This computer"))
                return tree->topLevelItem(i);
        return nullptr;
    };
    ShowReviewPanel panel(m_doc);
    m_doc->showReview()->run();
    // Nothing to do about this computer: no section at all (his ask 2026-12-23).
    QVERIFY(section(panel.tree()) == nullptr);

    // A STOP whose board is not in the show, and a board's console key: a row each, with what to do.
    DeskRecord *desk = m_doc->deskRecord();
    DeskRecord::Binding b;
    b.identity = "midi:APC MINI";
    b.device = "APC MINI";
    b.plugin = "MIDI";
    b.channel = 200;
    b.control = "Note 72";
    QVERIFY(desk->setBinding(DeskRecord::Stop, b));
    DeskRecord::Job j;
    j.identity = "midi:iCON P1-M V1.08";
    j.device = "iCON P1-M V1.08";
    j.plugin = "MIDI";
    j.channel = 300;
    j.control = "F1";
    j.job = "blackout";
    QVERIFY(desk->setJobs({ j }));
    m_doc->showReview()->run();
    QTreeWidgetItem *s = section(panel.tree());
    QVERIFY(s != nullptr);
    QCOMPARE(s->text(0), QString("This computer (2)"));
    QCOMPARE(s->childCount(), 2);
    QVERIFY(!(s->flags() & Qt::ItemIsSelectable));
    QVERIFY2(s->child(0)->text(1).startsWith("STOP does nothing: APC MINI is not connected"),
             qPrintable(s->child(0)->text(1)));
    QVERIFY(s->child(0)->text(1).contains("How to fix:"));
    QVERIFY2(s->child(1)->text(1).startsWith("iCON P1-M V1.08 is not plugged in: its 1 console key"),
             qPrintable(s->child(1)->text(1)));
    // Each goes to its place: the desk's roles, and that board's own page.
    QList<QPair<QString, QVariantList>> went;
    ShowReviewPanel::setJumper([&went](QWidget *, const QString &jump, const QVariantList &data) {
        went << qMakePair(jump, data);
        return true;
    });
    auto unjump = qScopeGuard([]() { ShowReviewPanel::setJumper(ShowReviewPanel::Jumper()); });
    for (int i = 0; i < 2; ++i)
    {
        panel.tree()->clearSelection();
        panel.tree()->setCurrentItem(s->child(i));
        QVERIFY(panel.fixButton()->isEnabled());
        QVERIFY(!panel.acceptButton()->isEnabled());        // this computer's, never the show's to answer
        emit panel.tree()->itemDoubleClicked(s->child(i), 1);
    }
    QCOMPARE(went.count(), 2);
    QCOMPARE(went.at(0).first, QString("deskroles"));
    QCOMPARE(went.at(1).first, QString("board"));
    QCOMPARE(went.at(1).second, QVariantList() << QString("midi:iCON P1-M V1.08"));
}

/* "We might want to collect similar issues under the same heading by cue"
   (2026-12-23): a check with several rows is named once, with how to fix it
   once; a cue with several of them is named once too. And the Songs choice. */
void ShowReviewPanel_Test::alikeRowsShareAHeadingByCue()
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 pid = st->addProduction("Show");
    QVERIFY(st->setNumbering(pid, ShowTree::Numbering::ShowPartIteration));
    const quint32 list = st->addCueList(pid, "Main");
    const quint32 first = st->addCueNumbered(list, "1.0.1", "Opening");
    FixtureGroup *wash = new FixtureGroup(m_doc);
    wash->setName("Wash");
    QVERIFY(m_doc->addFixtureGroup(wash));
    QVERIFY(wash->assignFixture(dimmer(m_doc, "Wash 1", 40)->id()));
    for (int song = 2; song <= 5; ++song)
    {
        // Each song written: its own wash, the specials never touched.
        const quint32 top = st->addCueNumbered(list, QString("%1.0.1").arg(song), QString("Song %1").arg(song));
        ShowTree::Target t;
        t.groups = { wash->id() };
        ShowTree::Look look;
        look.key = ShowTree::KeyDimmer;
        look.value = QString::number(100 + song);
        QVERIFY(st->setLayerLook(top, st->addLayer(top, t), look));
    }
    for (const char *name : { "Special SL", "Special SR" })
    {
        FixtureGroup *g = new FixtureGroup(m_doc);
        g->setName(name);
        QVERIFY(m_doc->addFixtureGroup(g));
        QVERIFY(g->assignFixture(dimmer(m_doc, name, 50 + 10 * g->id())->id()));
        ShowTree::Target t;
        t.groups = { g->id() };
        const quint32 layer = st->addLayer(first, t);
        ShowTree::Look look;
        look.key = ShowTree::KeyDimmer;
        look.value = "255";
        QVERIFY(st->setLayerLook(first, layer, look));
    }
    ShowReviewPanel panel(m_doc);
    panel.setSearch("CUE-0");
    panel.recheck();

    // Two lights left on from one cue: the check, the cue, then a row each that doesn't name them again.
    QVERIFY(panel.selectCheck("CUE-01"));
    QTreeWidgetItem *row = panel.tree()->currentItem();
    QTreeWidgetItem *cue = row->parent();
    QVERIFY(cue != nullptr && cue->parent() != nullptr);
    QTreeWidgetItem *check = cue->parent();
    QVERIFY2(check->text(0).startsWith(QString::fromUtf8("CUE-01 · ")) && check->text(0).contains("(2)"),
             qPrintable(check->text(0)));
    QCOMPARE(check->text(0).count("How to fix:"), 1);
    QVERIFY2(cue->text(0).contains("1.0.1") && cue->text(0).contains("Opening"), qPrintable(cue->text(0)));
    QCOMPARE(cue->childCount(), 2);
    for (int i = 0; i < 2; ++i)
    {
        const QString text = cue->child(i)->text(1);
        QVERIFY2(text.startsWith("Special S") && !text.contains("1.0.1") && !text.contains("How to fix"), qPrintable(text));
    }
    // The heading picks all of its rows: one note answers for them.
    panel.tree()->setCurrentItem(check);
    QCOMPARE(panel.selectedFindings().count(), 2);
    QVERIFY(panel.acceptButton()->isEnabled());
    // A double-click on the cue goes to it, one on the check folds it, and it stays folded.
    QList<QVariantList> went;
    ShowReviewPanel::setJumper([&went](QWidget *, const QString &jump, const QVariantList &data) {
        if (jump == QLatin1String("cue"))
            went << data;
        return true;
    });
    panel.tree()->setCurrentItem(cue);
    emit panel.tree()->itemDoubleClicked(cue, 0);
    ShowReviewPanel::setJumper(ShowReviewPanel::Jumper());
    QCOMPARE(went, QList<QVariantList>() << (QVariantList() << first));

    // Every song carries them on, so the show reads as one that flows, and says so.
    QVERIFY(panel.songsBox() != nullptr);
    QCOMPARE(panel.songsBox()->currentData().toInt(), int(ShowReview::WorkItOut));
    QVERIFY2(panel.songsBox()->currentText().startsWith("Flow into each other"), qPrintable(panel.songsBox()->currentText()));
    QVERIFY(!panel.selectCheck("CUE-02"));
    // Told that each song starts clean: the tops are asked for, at once.
    const int clean = panel.songsBox()->findData(int(ShowReview::SongsStartClean));
    panel.songsBox()->setCurrentIndex(clean);
    emit panel.songsBox()->activated(clean);
    QCOMPARE(m_doc->showReview()->songFlow(), ShowReview::SongsStartClean);
    QVERIFY(panel.selectCheck("CUE-02"));
}

QTEST_MAIN(ShowReviewPanel_Test)

/* One tooltip and one set of answers for a warning wherever it shows: the
   "⚠ cyc" mark on a cue, the footer chip, a Review row. A right-click clears
   it without the Review panel. */
void ShowReviewPanel_Test::warningMarksShareDetailAndAnswers()
{
    Fixture *front = nullptr;
    const QList<quint32> cues = backwashShow(m_doc, &front);
    ShowTreeView view(nullptr, m_doc);
    m_doc->showReview()->run();
    auto rowOfCue = [&view](quint32 id) -> QTreeWidgetItem * {
        for (QTreeWidgetItemIterator it(view.tree()); *it; ++it)
            if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::CueNode
                && (*it)->data(0, ShowTreeView::IdRole).toUInt() == id)
                return *it;
        return nullptr;
    };
    const QList<ReviewFinding> onCue = ShowReviewMarker::cueFindings(m_doc, cues.last());
    QCOMPARE(onCue.count(), 1);
    // The detail: which fixture, how much, on what, the cues, the answers.
    const QString tip = ShowReviewMarker::tooltip(m_doc, onCue);
    QVERIFY2(tip.contains("Front 1") && tip.contains("about") && tip.contains("Cyc"), qPrintable(tip));
    QVERIFY(tip.contains("PWR-12"));
    QVERIFY(tip.contains("One") && tip.contains("Two"));         // lands in both cues
    QVERIFY(tip.contains("I Meant It") && tip.contains("Open in Show Review"));
    // The same builder on the cue's mark, a Review row's badge and the footer.
    QVERIFY(rowOfCue(cues.last())->toolTip(ShowTreeView::FlagsCol).contains(tip.mid(4, tip.size() - 9)));
    ShowReviewPanel panel(m_doc);
    panel.recheck();
    QTreeWidgetItem *row = rowOf(panel.tree(), "PWR-12");
    QVERIFY(row != nullptr);
    QCOMPARE(row->toolTip(0), tip);
    QVERIFY(ShowReviewMarker::tooltip(m_doc, ShowReviewMarker::openFindings(m_doc)).contains("Front 1"));

    // The mark's menu: the canon, the backwash answers.
    QMenu menu;
    {
        ContextMenu cm(&menu);
        ShowReviewMarker::fillMenu(cm, m_doc, onCue, nullptr);
    }
    QVERIFY2(ContextMenu::checkCanon(&menu).isEmpty(), qPrintable(ContextMenu::checkCanon(&menu).join("; ")));
    QAction *meantAct = menu.findChild<QAction *>("reviewMeant");
    QVERIFY(meantAct != nullptr);
    QVERIFY(menu.findChild<QAction *>("reviewShowMe") != nullptr);
    QVERIFY(menu.findChild<QAction *>("reviewOpen") != nullptr);
    QCOMPARE(menu.actions().first()->objectName(), QStringLiteral("reviewOpen"));
    // Show Me: the layer that lights it.
    QString jump;
    ShowReviewPanel::setJumper([&](QWidget *, const QString &j, const QVariantList &) { jump = j; return true; });
    menu.findChild<QAction *>("reviewShowMe")->trigger();
    QCOMPARE(jump, QStringLiteral("cue"));
    ShowReviewPanel::setJumper(ShowReviewPanel::Jumper());
    // I Meant It from the mark: kept on the layer, the marks go, no panel.
    QVERIFY(ShowReviewPanel::shared() == nullptr);
    meantAct->trigger();
    QCOMPARE(m_doc->showTree()->cue(cues.first())->layers.first().meantOnScenery, QList<quint32>() << front->id());
    QVERIFY(!rowOfCue(cues.last())->text(ShowTreeView::FlagsCol).contains(QStringLiteral("⚠ cyc")));
    QVERIFY(ShowReviewMarker::cueFindings(m_doc, cues.last()).isEmpty());
    QVERIFY(ShowReviewPanel::shared() == nullptr);
    // Not Meant takes it back, the same engine call as the panel's.
    ReviewFinding intended;
    for (const ReviewFinding &f : m_doc->showReview()->lastResult().findings)
        if (f.check == "PWR-12")
            intended = f;
    QVERIFY(intended.intended);
    QVERIFY(ShowReviewMarker::notMeant(m_doc, intended));
    QVERIFY(rowOfCue(cues.last())->text(ShowTreeView::FlagsCol).contains(QStringLiteral("⚠ cyc")));

    // Several open warnings (the footer chip): one submenu each, canon kept.
    QMenu many;
    {
        ContextMenu cm(&many);
        ShowReviewMarker::fillMenu(cm, m_doc, ShowReviewMarker::openFindings(m_doc), nullptr);
    }
    QVERIFY(ContextMenu::checkCanon(&many).isEmpty());
    QVERIFY(many.findChild<QMenu *>("reviewFinding0") != nullptr);
    // Any other check's mark offers Not a Problem… (with a note), never I Meant It.
    for (const ReviewFinding &f : ShowReviewMarker::openFindings(m_doc))
    {
        if (f.check == "PWR-12")
            continue;
        QMenu other;
        {
            ContextMenu cm(&other);
            ShowReviewMarker::fillMenu(cm, m_doc, { f }, nullptr);
        }
        QVERIFY(other.findChild<QAction *>("reviewAccept") != nullptr);
        QVERIFY(other.findChild<QAction *>("reviewMeant") == nullptr);
        QVERIFY(ShowReviewMarker::meant(m_doc, f, nullptr, "on purpose"));
        break;
    }
}

/* Open (amber "⚠ cyc"), Meant (green "cyc ✓"), Not a Problem (no badge, listed
   under Accepted): every change from the cue's badge, a Review row and the
   footer chip's menu, one undo step each for the mark. */
void ShowReviewPanel_Test::threeStatesEverywhere()
{
    Fixture *front = nullptr;
    const QList<quint32> cues = backwashShow(m_doc, &front);
    ShowTreeView view(nullptr, m_doc);
    ShowReview *sr = m_doc->showReview();
    sr->run();
    auto rowOfCue = [&view](quint32 id) -> QTreeWidgetItem * {
        for (QTreeWidgetItemIterator it(view.tree()); *it; ++it)
            if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::CueNode
                && (*it)->data(0, ShowTreeView::IdRole).toUInt() == id)
                return *it;
        return nullptr;
    };
    const QColor normal(Qt::gray);
    auto pieces = [&](quint32 cue) {
        QTreeWidget *tw = view.tree();
        QTreeWidgetItem *item = rowOfCue(cue);
        tw->setCurrentItem(item, ShowTreeView::FlagsCol);
        return ShowTreeView::flagPieces(tw->currentIndex(), normal);
    };
    auto menuFor = [&](const QList<ReviewFinding> &fs) {
        QMenu *m = new QMenu;
        ContextMenu cm(m);
        ShowReviewMarker::fillMenu(cm, m_doc, fs, nullptr);
        return m;
    };
    auto only = [&]() {
        for (const ReviewFinding &f : sr->lastResult().findings)
            if (f.check == "PWR-12")
                return f;
        return ReviewFinding();
    };
    auto state = [&]() { return QString(only().intended ? "meant" : only().isOpen() ? "open" : "notaproblem"); };
    const quint32 first = cues.first(), last = cues.last();

    // Open: amber "⚠ cyc"; the chip counts it.
    QCOMPARE(state(), QStringLiteral("open"));
    QCOMPARE(pieces(last).first().first, QStringLiteral("⚠ cyc"));
    QCOMPARE(pieces(last).first().second, ShowTreeView::warningColour());
    const int others = sr->lastResult().open[ReviewFinding::Blocker] + sr->lastResult().open[ReviewFinding::Warning] - 1;
    QVERIFY(others >= 0);
    auto summary = [&](int open, int meant, int notAProblem) {
        return QStringLiteral("%1 open · %2 meant · %3 not a problem").arg(open + others).arg(meant).arg(notAProblem);
    };
    QCOMPARE(ShowReviewMarker::stateSummary(m_doc), summary(1, 0, 0));
    {
        QScopedPointer<QMenu> m(menuFor(ShowReviewMarker::cueAll(m_doc, last)));
        QVERIFY(m->findChild<QAction *>("reviewMeant") && m->findChild<QAction *>("reviewAccept"));
        QVERIFY(!m->findChild<QAction *>("reviewNotMeant") && !m->findChild<QAction *>("reviewReopen"));
        QVERIFY(ContextMenu::checkCanon(m.data()).isEmpty());
        // Open -> Meant, from the cue's badge.
        m->findChild<QAction *>("reviewMeant")->trigger();
    }
    // Meant: green "cyc ✓" on the cue it starts in, who/when on hover; not counted open.
    QCOMPARE(state(), QStringLiteral("meant"));
    QCOMPARE(m_doc->showTree()->undoText(), QStringLiteral("I meant it"));
    QCOMPARE(pieces(first).first().first, QStringLiteral("cyc ✓"));
    QCOMPARE(pieces(first).first().second, ShowTreeView::meantColour(normal));
    QVERIFY(ShowTreeView::meantColour(normal) != ShowTreeView::warningColour());
    QVERIFY(!rowOfCue(first)->text(ShowTreeView::FlagsCol).contains("⚠"));
    const QString meantTip = rowOfCue(first)->toolTip(ShowTreeView::FlagsCol);
    QVERIFY2(meantTip.contains("Meant") && meantTip.contains("Not Meant") && meantTip.contains("Not a Problem…"),
             qPrintable(meantTip));
    if (!ShowReview::defaultName().isEmpty())
        QVERIFY(meantTip.contains(ShowReview::defaultName()));
    QCOMPARE(ShowReviewMarker::stateSummary(m_doc), summary(0, 1, 0));
    QCOMPARE(ShowReviewMarker::cueFindings(m_doc, first).count(), 0);
    QCOMPARE(ShowReviewMarker::cueMeant(m_doc, first).count(), 1);

    // Review panel: its own "Meant" group, I Meant It no longer on offer.
    ShowReviewPanel panel(m_doc);
    panel.setFilter(ShowReviewPanel::All);
    panel.recheck();
    auto group = [&panel](const QString &prefix) -> QTreeWidgetItem * {
        for (int i = 0; i < panel.tree()->topLevelItemCount(); ++i)
            if (panel.tree()->topLevelItem(i)->text(0).startsWith(prefix))
                return panel.tree()->topLevelItem(i);
        return nullptr;
    };
    QVERIFY(group("Meant (1)") != nullptr);
    QVERIFY(group("Not a Problem") == nullptr);
    panel.tree()->clearSelection();
    rowOf(panel.tree(), "PWR-12")->setSelected(true);
    QCOMPARE(panel.reopenButton()->text(), QStringLiteral("Not Meant"));
    QVERIFY(panel.acceptButton()->isEnabled());

    // Meant -> Open, from the Review row's button.
    panel.reopenButton()->click();
    QCOMPARE(state(), QStringLiteral("open"));
    QVERIFY(rowOfCue(first)->text(ShowTreeView::FlagsCol).contains("⚠ cyc"));
    QVERIFY(group("Meant") == nullptr);
    // Open -> Meant, row button; then Meant -> Open from the cue badge's menu.
    panel.tree()->clearSelection();
    rowOf(panel.tree(), "PWR-12")->setSelected(true);
    panel.acceptButton()->click();
    QCOMPARE(state(), QStringLiteral("meant"));
    {
        QScopedPointer<QMenu> m(menuFor(ShowReviewMarker::cueAll(m_doc, first)));
        QVERIFY(m->findChild<QAction *>("reviewNotMeant") && m->findChild<QAction *>("reviewAccept"));
        QVERIFY(!m->findChild<QAction *>("reviewMeant"));
        m->findChild<QAction *>("reviewNotMeant")->trigger();
    }
    QCOMPARE(state(), QStringLiteral("open"));

    // Open -> Not a Problem, from the footer chip's menu (the open list): no badge anywhere.
    {
        QScopedPointer<QMenu> m(menuFor(ShowReviewMarker::openFindings(m_doc)));
        QVERIFY(m->findChild<QAction *>("reviewAccept") != nullptr);
    }
    QVERIFY(ShowReviewMarker::notAProblem(m_doc, only(), nullptr, "a scrim hides it"));
    QCOMPARE(state(), QStringLiteral("notaproblem"));
    for (quint32 c : cues)
    {
        QVERIFY(!rowOfCue(c)->text(ShowTreeView::FlagsCol).contains("cyc"));
        QVERIFY(view.backwashFindingKey(c).isEmpty());
    }
    QCOMPARE(ShowReviewMarker::stateSummary(m_doc), summary(0, 0, 1));
    panel.recheck();
    QVERIFY(group("Not a Problem (1)") != nullptr);
    QVERIFY(group("Meant") == nullptr);
    // Not a Problem -> Open (Reopen), from the Review row's right-click menu.
    panel.tree()->clearSelection();
    rowOf(panel.tree(), "PWR-12")->setSelected(true);
    {
        QScopedPointer<QMenu> m(menuFor(panel.selectedFindings()));
        QVERIFY(m->findChild<QAction *>("reviewReopen") != nullptr);
        QVERIFY(!m->findChild<QAction *>("reviewMeant") && !m->findChild<QAction *>("reviewAccept"));
        m->findChild<QAction *>("reviewReopen")->trigger();
    }
    QCOMPARE(state(), QStringLiteral("open"));
    QVERIFY(rowOfCue(last)->text(ShowTreeView::FlagsCol).contains("⚠ cyc"));

    // Meant -> Not a Problem: the mark comes off, the acceptance stays, the cue is clean.
    QVERIFY(ShowReviewMarker::meant(m_doc, only(), nullptr, "front light spills on purpose"));
    QCOMPARE(state(), QStringLiteral("meant"));
    QVERIFY(ShowReviewMarker::notAProblem(m_doc, only(), nullptr, "fine"));
    QCOMPARE(state(), QStringLiteral("notaproblem"));
    QVERIFY(m_doc->showTree()->cue(first)->layers.first().meantOnScenery.isEmpty());
    QVERIFY(!rowOfCue(first)->text(ShowTreeView::FlagsCol).contains("cyc"));
    QCOMPARE(only().acceptedNote, QStringLiteral("fine"));
    // Not a Problem again from the row (Reopen), then Open -> Not a Problem via the panel button needs a note: skipped (dialog).
    QVERIFY(ShowReviewMarker::notMeant(m_doc, only()));
    QCOMPARE(state(), QStringLiteral("open"));
    Q_UNUSED(front)
}

/* Pictures of the three states (Q207), only when QLC_WARN_SHOTS names a
   folder: the cue rows, the hover, the right-click menus and the Review
   panel, dark theme, at the widgets' minimum, 1280x800 and 1920x1080. */
/* MOV-15 on his eight Circle spots: one row for the kind, the single lights
   listed inside it, answered once with a note, and listed under Not a
   Problem from then on. QLC_SHOT_DIR keeps pictures of each step. */
void ShowReviewPanel_Test::aKindIsOneWarningWithItsLightsInside()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    const QPalette was = qApp->palette();
    if (!dir.isEmpty())
    {
        QDir().mkpath(dir);
        qApp->setPalette(App::themePalette(App::ThemeBlue, was));
    }
    QLCFixtureDef *def = new QLCFixtureDef();
    QCOMPARE(def->loadXML(QStringLiteral(TEST_FIXTURE_DIR) + "Branson-LED-Movinghead+Circle.qxf"), QFile::NoError);
    ShowTree::Target spots;
    for (int i = 0; i < 8; ++i)
    {
        Fixture *fx = new Fixture(m_doc);
        fx->setName(QStringLiteral("Circle %1").arg(i + 1));
        fx->setFixtureDefinition(def, def->mode(QStringLiteral("12 Channel")));
        fx->setAddress(quint32(300 + i * 12));
        QVERIFY(m_doc->addFixture(fx));
        spots.fixtures << fx->id();
    }
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("Show"), "Main");
    const quint32 setup = st->addCue(list, -1, "Setup");
    const quint32 ahhs = st->addCue(list, 0, "First Ahhs");
    st->addCue(list, 1, "Music Start");
    auto look = [&](quint32 cue, const QString &key, QLCPalette::PaletteType type, const QVariant &v) {
        QLCPalette *p = new QLCPalette(type, m_doc);
        p->setValue(v);
        m_doc->addPalette(p);
        const ShowTree::Cue c = *st->cueList(list)->cue(cue);
        ShowTree::Look l;
        l.key = key;
        l.palettes = { p->id() };
        QVERIFY(st->setLayerLook(cue, c.layers.isEmpty() ? st->addLayer(cue, spots) : c.layers.first().id, l));
    };
    look(setup, ShowTree::KeyColour, QLCPalette::Color, QStringLiteral("#ffffff"));
    look(setup, ShowTree::KeyDimmer, QLCPalette::Dimmer, 255);
    look(ahhs, ShowTree::KeyDimmer, QLCPalette::Dimmer, 0);
    m_doc->programmer()->setAutoMoveInBlack(true);

    ShowReviewPanel panel(m_doc);
    panel.resize(1000, 330);
    panel.setSearch("MOV-15");
    panel.recheck();
    auto shot = [&](QWidget *w, const QString &name) {
        if (dir.isEmpty())
            return;
        w->show();
        QApplication::processEvents();
        QVERIFY(w->grab().save(QStringLiteral("%1/%2.png").arg(dir, name)));
    };
    QVERIFY(panel.selectCheck("MOV-15"));
    QCOMPARE(panel.selectedFindings().count(), 1);
    QTreeWidgetItem *row = rowOf(panel.tree(), "MOV-15");
    QVERIFY(row != nullptr);
    QCOMPARE(row->childCount(), 2);
    QVERIFY2(row->child(0)->text(1).contains("Circle 8"), qPrintable(row->child(0)->text(1)));
    QVERIFY(!(row->child(0)->flags() & Qt::ItemIsSelectable));      // one answer for all
    QVERIFY(!row->isExpanded());
    row->setExpanded(true);
    panel.recheck();
    row = rowOf(panel.tree(), "MOV-15");
    QVERIFY(row != nullptr && row->isExpanded());                   // still open to read
    // Every line of it is there to read, How to fix included, at any width.
    panel.show();
    for (int width : { 1000, 560 })
    {
        panel.resize(width, 520);
        QApplication::processEvents();
        const int column = panel.tree()->columnWidth(1);
        const int need = panel.tree()->fontMetrics().boundingRect(QRect(0, 0, column - 8, 10000),
                             Qt::TextWordWrap, row->text(1)).height();
        const int has = panel.tree()->visualItemRect(row).height();
        QVERIFY2(has >= need, qPrintable(QStringLiteral("%1 px wide: %2 of %3 px").arg(width).arg(has).arg(need)));
    }
    panel.resize(1000, 330);
    shot(&panel, "accept-1-open");

    if (!dir.isEmpty())
    {
        // The dialog Not a Problem… opens, as it asks.
        QTimer::singleShot(300, &panel, [&]() {
            if (QWidget *ask = QApplication::activeModalWidget())
            {
                ask->grab().save(QStringLiteral("%1/accept-1b-note.png").arg(dir));
                ask->close();
            }
        });
        panel.findChild<QPushButton *>("showReviewAccept")->click();
        QVERIFY(panel.selectCheck("MOV-15"));
    }
    // Accepting asks for a note; the show keeps it.
    QVERIFY(panel.acceptSelected("These rings go out with the dimmer", "sandinak"));
    QVERIFY(rowOf(panel.tree(), "MOV-15") == nullptr);
    panel.setFilter(ShowReviewPanel::AcceptedOnly);
    row = rowOf(panel.tree(), "MOV-15");
    QVERIFY(row != nullptr);
    QVERIFY(row->text(1).contains("These rings go out with the dimmer"));
    shot(&panel, "accept-2-accepted");

    // The ring in another colour: back in the open list, with the old note.
    look(setup, ShowTree::KeyColour, QLCPalette::Color, QStringLiteral("#0000ff"));
    panel.setFilter(ShowReviewPanel::OpenOnly);
    panel.recheck();
    row = rowOf(panel.tree(), "MOV-15");
    QVERIFY(row != nullptr);
    QVERIFY(row->text(1).contains("Changed since"));
    shot(&panel, "accept-3-changed");
    if (!dir.isEmpty())
        qApp->setPalette(was);
}

/* The panel with a show that has findings of every kind (QLC_SHOT_DIR, set
   by check-all --shots): the how-to line, the Fix buttons and the
   right-click menu, at three sizes. */
void ShowReviewPanel_Test::fixShots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR not set");
    QDir().mkpath(dir);
    const QPalette was = qApp->palette();
    qApp->setPalette(App::themePalette(App::ThemeVSCodeDark, was));
    Fixture *spare = dimmer(m_doc, "Spot 3", 200);
    m_doc->unpatchFixture(spare->id());
    Fixture *past = dimmer(m_doc, "Wash 9", 300);
    past->setAddress(512);
    ShowReviewPanel panel(m_doc);
    panel.setFilter(ShowReviewPanel::All);
    panel.recheck();
    const QList<QPair<QString, QSize>> sizes {
        { "min", QSize(520, 360) }, { "1280x800", QSize(1280, 800) }, { "1920x1080", QSize(1920, 1080) } };
    for (const auto &sz : sizes)
    {
        panel.resize(sz.second);
        panel.show();
        QApplication::processEvents();
        panel.grab().save(QStringLiteral("%1/review-fix-%2.png").arg(dir, sz.first));
    }
    panel.selectCheck("PAT-01");
    QMenu *menu = panel.buildRowMenu(&panel);
    menu->grab().save(QStringLiteral("%1/review-fix-menu.png").arg(dir));
    delete menu;
    qApp->setPalette(was);
}

void ShowReviewPanel_Test::screenshots()
{
    const QString dir = qEnvironmentVariable("QLC_WARN_SHOTS");
    if (dir.isEmpty())
        QSKIP("QLC_WARN_SHOTS not set");
    QDir().mkpath(dir);
    const QString tag = qEnvironmentVariable("QLC_WARN_TAG", "after");
    const QPalette was = qApp->palette();
    qApp->setPalette(App::themePalette(App::ThemeVSCodeDark, was));
    ShowReview::setDefaultName("Sam");
    Fixture *front = nullptr;
    const QList<quint32> cues = backwashShow(m_doc, &front);
    ShowTreeView view(nullptr, m_doc);
    ShowReview *sr = m_doc->showReview();
    sr->run();
    ShowReviewPanel panel(m_doc);
    panel.setFilter(ShowReviewPanel::All);
    const QList<QPair<QString, QSize>> sizes {
        { "min", QSize() }, { "1280x800", QSize(1280, 800) }, { "1920x1080", QSize(1920, 1080) } };
    auto only = [&]() {
        for (const ReviewFinding &f : sr->lastResult().findings)
            if (f.check == "PWR-12")
                return f;
        return ReviewFinding();
    };
    auto snapAll = [&](const QString &state) {
        panel.recheck();
        for (const auto &sz : sizes)
        {
            for (QWidget *w : { static_cast<QWidget *>(&view), static_cast<QWidget *>(&panel) })
            {
                w->resize(sz.second.isValid() ? sz.second : w->minimumSizeHint());
                w->show();
                QTest::qWait(30);
            }
            view.tree()->expandAll();
            QTest::qWait(30);
            QVERIFY(view.grab().save(QStringLiteral("%1/%2-cues-%3-%4.png").arg(dir, tag, state, sz.first)));
            QVERIFY(panel.grab().save(QStringLiteral("%1/%2-review-%3-%4.png").arg(dir, tag, state, sz.first)));
        }
        // The tree scrolled to its flags column (the pane is narrow at 1280).
        view.tree()->horizontalScrollBar()->setValue(view.tree()->horizontalScrollBar()->maximum());
        QTest::qWait(30);
        QVERIFY(view.tree()->grab().save(QStringLiteral("%1/%2-tree-%3.png").arg(dir, tag, state)));
        view.tree()->horizontalScrollBar()->setValue(0);
        // The hover on the cue badge: its rich text on a tooltip-styled label.
        QTreeWidgetItem *item = nullptr;
        for (QTreeWidgetItemIterator it(view.tree()); *it; ++it)
            if ((*it)->data(0, ShowTreeView::IdRole).toUInt() == cues.first()
                && (*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::CueNode)
                item = *it;
        QVERIFY(item != nullptr);
        QLabel tip(item->toolTip(ShowTreeView::FlagsCol));
        tip.setTextFormat(Qt::RichText);
        tip.setWordWrap(true);
        tip.setMargin(6);
        tip.setFrameShape(QFrame::Box);
        tip.setAutoFillBackground(true);
        tip.setPalette(QToolTip::palette());
        tip.setFixedWidth(520);
        tip.setFixedHeight(tip.heightForWidth(520));
        tip.show();
        QVERIFY(tip.grab().save(QStringLiteral("%1/%2-hover-%3.png").arg(dir, tag, state)));
    };
    auto snapMenu = [&](const QList<ReviewFinding> &fs, const QString &name) {
        QMenu m;
        m.setToolTipsVisible(true);
        {
            ContextMenu cm(&m);
            ShowReviewMarker::fillMenu(cm, m_doc, fs, nullptr);
        }
        m.ensurePolished();
        m.resize(m.sizeHint());
        m.show();
        QTest::qWait(30);
        QVERIFY(m.grab().save(QStringLiteral("%1/%2-menu-%3.png").arg(dir, tag, name)));
    };
    snapAll("open");
    snapMenu(ShowReviewMarker::cueAll(m_doc, cues.first()), "open");
    QVERIFY(ShowReviewMarker::meant(m_doc, only(), nullptr, "cyc wash for the finale"));
    snapAll("meant");
    snapMenu(ShowReviewMarker::cueAll(m_doc, cues.first()), "meant");
    QVERIFY(ShowReviewMarker::notAProblem(m_doc, only(), nullptr, "a scrim hides it"));
    snapAll("notaproblem");
    panel.tree()->clearSelection();
    rowOf(panel.tree(), "PWR-12")->setSelected(true);
    snapMenu(panel.selectedFindings(), "notaproblem");
    qApp->setPalette(was);
    Q_UNUSED(front)
}

/* "Why is mix in warning colour if the cyc warning is on the same line?" Only
   a warning's badge takes the warning colour; Mix and the rest keep the row's. */
void ShowReviewPanel_Test::onlyTheWarningBadgeIsColoured()
{
    const QList<quint32> cues = backwashShow(m_doc, nullptr);
    ShowTreeController *st = m_doc->showTree();
    QVERIFY(st->edit("mix", [](QList<ShowTree::Production> &tree) {
        for (ShowTree::Production &p : tree)
            for (ShowTree::CueList &l : p.lists)
                for (ShowTree::Cue &c : l.cues)
                    c.mixOverlap = true;
        return true;
    }));
    ShowTreeView view(nullptr, m_doc);
    m_doc->showReview()->run();
    auto rowOfCue = [&view](quint32 id) -> QTreeWidgetItem * {
        for (QTreeWidgetItemIterator it(view.tree()); *it; ++it)
            if ((*it)->data(0, ShowTreeView::KindRole).toInt() == ShowTreeView::CueNode
                && (*it)->data(0, ShowTreeView::IdRole).toUInt() == id)
                return *it;
        return nullptr;
    };
    const QColor normal(Qt::gray);
    auto pieces = [&](quint32 cue) {
        QTreeWidgetItem *item = rowOfCue(cue);
        const QModelIndex idx = view.tree()->model()->index(view.tree()->indexOfTopLevelItem(item), 0);
        Q_UNUSED(idx)
        // The item's own index in the flags column.
        QTreeWidget *tw = view.tree();
        QModelIndex at;
        for (QTreeWidgetItemIterator it(tw); *it; ++it)
            if (*it == item)
            {
                tw->setCurrentItem(item, ShowTreeView::FlagsCol);
                at = tw->currentIndex();
            }
        return ShowTreeView::flagPieces(at, normal);
    };
    // With a warning: "mix" in the row's colour, "⚠ cyc" in the warning colour.
    QList<QPair<QString, QColor>> p = pieces(cues.first());
    QCOMPARE(p.count(), 2);
    QCOMPARE(p.at(0).first, QStringLiteral("mix"));
    QCOMPARE(p.at(0).second, normal);
    QCOMPARE(p.at(1).first, QStringLiteral("⚠ cyc"));
    QCOMPARE(p.at(1).second, ShowTreeView::warningColour());
    // The cell itself is not one colour any more.
    QVERIFY(rowOfCue(cues.first())->foreground(ShowTreeView::FlagsCol).color() != ShowTreeView::warningColour());
    // Without a warning (the light dark in cue two): everything normal.
    QVERIFY(st->edit("dark", [&cues](QList<ShowTree::Production> &tree) {
        for (ShowTree::Production &pr : tree)
            for (ShowTree::CueList &l : pr.lists)
                for (ShowTree::Cue &c : l.cues)
                    if (c.id == cues.last())
                        c.layers.clear();
        return true;
    }));
    QVERIFY(st->edit("first only", [&cues](QList<ShowTree::Production> &tree) {
        for (ShowTree::Production &pr : tree)
            for (ShowTree::CueList &l : pr.lists)
                for (ShowTree::Cue &c : l.cues)
                    if (c.id == cues.first())
                        c.layers.clear();
        return true;
    }));
    m_doc->showReview()->run();
    p = pieces(cues.first());
    QCOMPARE(p.count(), 1);
    QCOMPARE(p.at(0).first, QStringLiteral("mix"));
    QCOMPARE(p.at(0).second, normal);
    // Needs work, the other warning badge: that word alone.
    QVERIFY(st->edit("needs work", [&cues](QList<ShowTree::Production> &tree) {
        for (ShowTree::Production &pr : tree)
            for (ShowTree::CueList &l : pr.lists)
                for (ShowTree::Cue &c : l.cues)
                    if (c.id == cues.first())
                        c.needsWork = true;
        return true;
    }));
    p = pieces(cues.first());
    // Needs work is an open note (Q212): its ✎ mark leads, in the warning colour.
    QCOMPARE(p.count(), 3);
    QCOMPARE(p.at(0).first, QStringLiteral("✎"));
    QCOMPARE(p.at(0).second, ShowTreeView::warningColour());
    QCOMPARE(p.at(1).second, normal);           // mix
    QCOMPARE(p.at(2).first, QStringLiteral("needs work"));
    QCOMPARE(p.at(2).second, ShowTreeView::warningColour());
}

/* "On the rig .. we shouldn't show colorization of the props .. they should be
   their correct color (black for risers)": a riser is drawn in its finish, not
   its plot colour; a warning on a cyc is an outline, its cloth keeps its colour. */
void ShowReviewPanel_Test::propsKeepTheirOwnColourOnTheRig()
{
    StagePlatform riser(0);
    riser.setColor(QColor("#dd4f18"));          // orange on the plot
    StructureStudioView::PropPaint pp = StructureStudioView::platformPaint(&riser);
    QCOMPARE(pp.fill, StagePlatform::defaultFinish());
    QVERIFY(pp.fill != riser.color());
    QVERIFY(!pp.outline);
    QVERIFY(pp.edge.lightness() > pp.fill.lightness());     // its edge still reads on the dark canvas
    riser.setFinish(QColor("#5a3a22"));
    QCOMPARE(StructureStudioView::platformPaint(&riser).fill, QColor("#5a3a22"));
    pp = StructureStudioView::platformPaint(&riser, true);
    QCOMPARE(pp.fill, QColor("#5a3a22"));                    // a warning never fills
    QVERIFY(pp.outline);

    // The cyc in its own colour; with PWR-12 open on it, the outline flag.
    backwashShow(m_doc, nullptr);
    Scenery *cyc = m_doc->monitorProperties()->sceneries().first();
    StructureStudioView view(m_doc, StructureStudioView::StageKind, 0);
    QVERIFY(!view.sceneryWarned(cyc->id()));                 // not reviewed yet
    m_doc->showReview()->run();
    QVERIFY(view.sceneryWarned(cyc->id()));
    const StructureStudioView::PropPaint cp = StructureStudioView::sceneryPaint(cyc, view.sceneryWarned(cyc->id()));
    QCOMPARE(cp.fill, Scenery::defaultColor(cyc->kind()));
    QVERIFY(cp.outline);
    QCOMPARE(StructureStudioView::sceneryPaint(cyc).fill, cp.fill);
    QVERIFY(!StructureStudioView::sceneryPaint(cyc).outline);
    cyc->setColor(QColor("#e2e4ec"));
    QCOMPARE(StructureStudioView::sceneryPaint(cyc).fill, QColor("#e2e4ec"));
}
