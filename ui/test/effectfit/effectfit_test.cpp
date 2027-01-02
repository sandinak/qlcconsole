/*
  Q Light Controller Plus - Test Unit
  effectfit_test.cpp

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
#include <QListWidget>
#include <QComboBox>
#include <QLineEdit>
#include <QToolButton>
#include <QLabel>
#include <QJSEngine>
#include <QTabBar>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTemporaryDir>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#include "effectbrowser.h"
#include "lookeditor.h"
#undef private
#include "effectscriptrunner.h"
#include "effectscriptcache.h"
#include "effectscript.h"
#include "effectorigin.h"
#include "effectfit.h"
#include "effectscripteditor.h"
#include "qlcfixturedef.h"
#include "qlcfixturemode.h"
#include "qlccapability.h"
#include "qlcchannel.h"
#include "qlcpalette.h"
#include "fixture.h"
#include "scene.h"
#include "doc.h"

#include "effectfit_test.h"

namespace
{
const QString kRoot = QString(QLC_TEST_RESOURCE_ROOT);

/** A fixture of the library in the show; "wled" puts it on the network. */
Fixture *add(Doc *doc, const QString &qxf, const QString &mode, bool wled = false)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    if (def->loadXML(kRoot + "fixtures/" + qxf) != QFile::NoError)
    {
        delete def;
        return nullptr;
    }
    Fixture *f = new Fixture(doc);
    f->setFixtureDefinition(def, def->mode(mode));
    f->setAddress(doc->fixtures().size() * 60);     // each its own place
    if (wled)
    {
        f->setConnection(Fixture::Network);
        f->setIPAddress("172.18.2.60");
    }
    return doc->addFixture(f) ? f : nullptr;
}

Fixture *kind(Doc *doc, const QString &which)
{
    if (which == "wled")    return add(doc, "WLED/WLED-Lantern.qxf", "Effect (15ch)", true);
    if (which == "mover")   return add(doc, "Ayrton/Ayrton-Rivale-Profile.qxf", "Standard");
    if (which == "par")     return add(doc, "Generic/Generic-Generic-RGB.qxf", "RGB");
    if (which == "bar")     return add(doc, "AFX/AFX-BARLED200-FX.qxf", "48 Channel");
    if (which == "spinner") return add(doc, "Cameo/Cameo-Movo-Beam-100.qxf", "15 Channel");
    if (which == "twoarm")  return add(doc, "Junman/Junman-2-Head.qxf", "16 Channel");
    if (which == "sharpy")  return add(doc, "Clay_Paky/Clay-Paky-Sharpy.qxf", "Vector");
    if (which == "dimmer")
    {
        Fixture *d = new Fixture(doc);
        d->setChannels(1);
        d->setAddress(doc->fixtures().size() * 60);
        return doc->addFixture(d) ? d : nullptr;
    }
    return nullptr;
}

EffectFit::Need needOf(Doc *doc, const QString &effect)
{
    if (effect == "WLED device effect")
        return EffectFit::wledNeed();
    EffectScriptCache *cache = doc->effectScriptRunner()->cache();
    return EffectFit::scriptNeed(cache->scriptMeta(effect).fixtureTypes, cache->scriptPath(effect));
}
}

void EffectFit_Test::init()
{
    m_doc = new Doc(this);
    m_doc->effectScriptRunner()->cache()->addDirectory(QDir(kRoot + "effectscripts"));
}

void EffectFit_Test::cleanup()
{
    delete m_doc;
    m_doc = nullptr;
}

void EffectFit_Test::whatFitsWhat_data()
{
    QTest::addColumn<QString>("fixture");
    QTest::addColumn<QString>("effect");
    QTest::addColumn<bool>("fits");

    // fixture kinds: wled lantern, moving head profile, rgb par, dimmer, pixel bar
    struct Row { const char *fixture; bool wled, rgb, position, gobo, iris, zoom, matrix, dimmerFx; };
    const Row rows[] = {
        //  fixture   WLED   RGB   Pos   Gobo  Iris  Zoom  Matrix Dimmer
        { "wled",     true,  true, false, false, false, false, false, true  },
        // The Rivale has CMY and a wheel, no RGB: colour effects run on it.
        { "mover",    false, true,  true, true,  true,  true,  false, false },
        { "par",      false, true, false, false, false, false, false, true  },
        { "dimmer",   false, false, false, false, false, false, false, true  },
        { "bar",      false, true, false, false, false, false, true,  true  },
    };
    for (const Row &r : rows)
    {
        const QString f = r.fixture;
        QTest::newRow(qPrintable(f + " / WLED device effect")) << f << "WLED device effect" << r.wled;
        QTest::newRow(qPrintable(f + " / Rainbow (colour)")) << f << "Rainbow" << r.rgb;
        QTest::newRow(qPrintable(f + " / Diamond (position)")) << f << "Diamond" << r.position;
        QTest::newRow(qPrintable(f + " / Gobo Chase")) << f << "Gobo Chase" << r.gobo;
        QTest::newRow(qPrintable(f + " / Iris Pulse")) << f << "Iris Pulse" << r.iris;
        QTest::newRow(qPrintable(f + " / Zoom Pulse")) << f << "Zoom Pulse" << r.zoom;
        QTest::newRow(qPrintable(f + " / Matrix Bars")) << f << "Matrix Bars" << r.matrix;
        QTest::newRow(qPrintable(f + " / Dimmer Phaser (intensity)")) << f << "Dimmer Phaser" << (r.dimmerFx || r.position);
        // The spreads: Spell Spread is a colour (a dimmer has none); Fire
        // Spread burns on anything that gives light.
        QTest::newRow(qPrintable(f + " / Spell Spread (colour)")) << f << "Spell Spread" << (r.rgb || r.position);
        QTest::newRow(qPrintable(f + " / Fire Spread")) << f << "Fire Spread" << true;
        QTest::newRow(qPrintable(f + " / Lightning Spread")) << f << "Lightning Spread" << true;
    }
    // Free Spin: heads whose definition gives them free pan/tilt rotation
    // (the Rivale has continuous rotation channels; a Sharpy's gobos and
    // prism turn, its head doesn't).
    QTest::newRow("spinner / Free Spin") << "spinner" << "Free Spin" << true;
    QTest::newRow("twoarm / Free Spin") << "twoarm" << "Free Spin" << true;
    QTest::newRow("mover / Free Spin") << "mover" << "Free Spin" << true;
    QTest::newRow("sharpy / Free Spin") << "sharpy" << "Free Spin" << false;
    QTest::newRow("par / Free Spin") << "par" << "Free Spin" << false;
    QTest::newRow("wled / Free Spin") << "wled" << "Free Spin" << false;
    QTest::newRow("bar / Free Spin") << "bar" << "Free Spin" << false;
    // Catch: a light that cannot point; Color Catch wants colour in it too.
    QTest::newRow("par / Catch") << "par" << "Catch" << true;
    QTest::newRow("dimmer / Catch") << "dimmer" << "Catch" << true;
    QTest::newRow("bar / Catch") << "bar" << "Catch" << true;
    QTest::newRow("mover / Catch") << "mover" << "Catch" << false;
    QTest::newRow("twoarm / Catch") << "twoarm" << "Catch" << false;
    QTest::newRow("par / Color Catch") << "par" << "Color Catch" << true;
    QTest::newRow("bar / Color Catch") << "bar" << "Color Catch" << true;
    QTest::newRow("dimmer / Color Catch") << "dimmer" << "Color Catch" << false;
    QTest::newRow("mover / Color Catch") << "mover" << "Color Catch" << false;
    // The last seconds played back: any light.
    for (const char *f : { "wled", "mover", "par", "dimmer", "bar" })
        for (const char *effect : { "Rewind", "Freeze", "Stutter", "Echo" })
            QTest::newRow(qPrintable(QString("%1 / %2").arg(f, effect))) << f << effect << true;
}

void EffectFit_Test::whatFitsWhat()
{
    QFETCH(QString, fixture);
    QFETCH(QString, effect);
    QFETCH(bool, fits);

    Fixture *f = kind(m_doc, fixture);
    QVERIFY(f != nullptr);
    const EffectFit::Targets t = EffectFit::targetsOf(m_doc, { f->id() });
    QVERIFY(t.known());
    const EffectFit::Need need = needOf(m_doc, effect);
    const EffectFit::Result r = EffectFit::fit(need, t);
    QVERIFY2(r.fits == fits, qPrintable(QString("%1 on %2: %3").arg(effect, fixture, r.why)));
    QCOMPARE(r.fits, fits);
    QCOMPARE(r.runsOn, fits ? 1 : 0);
    if (!fits)
        QVERIFY(!r.why.isEmpty());          // it says why
    else
        QVERIFY(r.why.isEmpty());           // all of one fixture: nothing to qualify
}

void EffectFit_Test::aMixedSetRunsOnSome()
{
    Fixture *a = kind(m_doc, "par"), *b = kind(m_doc, "par");
    Fixture *mover = kind(m_doc, "mover");
    Fixture *wled = kind(m_doc, "wled");
    QVERIFY(a && b && mover && wled);
    const QList<quint32> ids = { a->id(), b->id(), mover->id(), wled->id(), a->id() /* twice: counted once */ };
    const EffectFit::Targets t = EffectFit::targetsOf(m_doc, ids);
    QCOMPARE(t.fixtures.size(), 4);

    EffectFit::Result r = EffectFit::fit(needOf(m_doc, "Diamond"), t);
    QVERIFY(r.fits);
    QCOMPARE(r.runsOn, 1);
    QCOMPARE(r.of, 4);
    QVERIFY2(r.why.contains("1 of 4"), qPrintable(r.why));

    r = EffectFit::fit(EffectFit::wledNeed(), t);
    QVERIFY(r.fits);
    QCOMPARE(r.runsOn, 1);

    r = EffectFit::fit(needOf(m_doc, "Gobo Chase"), t);
    QCOMPARE(r.runsOn, 1);                  // the mover's wheel only
}

/* Free Spin on movers that free-rotate, movers that don't and pars: it
   runs on the ones that can, and says what the rest lack. */
void EffectFit_Test::freeSpinRunsOnHeadsThatFreeRotate()
{
    Fixture *a = kind(m_doc, "spinner"), *b = kind(m_doc, "twoarm");
    Fixture *sharpy = kind(m_doc, "sharpy"), *par = kind(m_doc, "par");
    QVERIFY(a && b && sharpy && par);
    const EffectFit::Targets t = EffectFit::targetsOf(m_doc, { a->id(), b->id(), sharpy->id(), par->id() });
    const EffectFit::Need need = needOf(m_doc, "Free Spin");
    QCOMPARE(need.types, QStringList("freerotate"));
    const EffectFit::Result r = EffectFit::fit(need, t);
    QVERIFY(r.fits);
    QCOMPARE(r.runsOn, 2);
    QCOMPARE(r.of, 4);
    QCOMPARE(r.why, QString("Runs on 2 of 4 fixtures (2 have no free rotation)"));
    // Filed with the movement effects.
    QCOMPARE(EffectScriptCache::categoryForTypes(need.types), QString("Position"));

    const EffectFit::Result none = EffectFit::fit(need, EffectFit::targetsOf(m_doc, { sharpy->id(), par->id() }));
    QVERIFY(!none.fits);
    QVERIFY2(none.why.contains("free (endless) pan or tilt rotation"), qPrintable(none.why));
}

/* Catch on a layer of spots and pars: it runs on the pars, the spots are
   what they catch. It is filed with the dimmer effects, Color Catch with the
   colour ones, and with nothing but movers it says why it is not offered. */
void EffectFit_Test::catchRunsOnLightsThatCannotPoint()
{
    Fixture *a = kind(m_doc, "par"), *b = kind(m_doc, "dimmer");
    Fixture *mover = kind(m_doc, "mover"), *sharpy = kind(m_doc, "sharpy");
    QVERIFY(a && b && mover && sharpy);
    const EffectFit::Targets t = EffectFit::targetsOf(m_doc, { a->id(), b->id(), mover->id(), sharpy->id() });
    const EffectFit::Need level = needOf(m_doc, "Catch"), colour = needOf(m_doc, "Color Catch");
    QCOMPARE(level.types, QStringList("fixed"));
    EffectFit::Result r = EffectFit::fit(level, t);
    QVERIFY(r.fits);
    QCOMPARE(r.runsOn, 2);
    QCOMPARE(r.of, 4);
    r = EffectFit::fit(colour, t);
    QVERIFY(r.fits);
    QCOMPARE(r.runsOn, 1);
    QCOMPARE(EffectScriptCache::categoryForTypes(level.types), QString("Dimmer"));
    QCOMPARE(EffectScriptCache::categoryForTypes(colour.types), QString("Color"));
    r = EffectFit::fit(level, EffectFit::targetsOf(m_doc, { mover->id(), sharpy->id() }));
    QVERIFY(!r.fits);
    QVERIFY2(r.why.contains("cannot point"), qPrintable(r.why));
}

/* Its preview in the effect list: a beam goes over the row, so some lights
   are up while others are not, and not the same ones a moment later. */
void EffectFit_Test::catchPreviewsABeamSweepingPast()
{
    EffectScriptCache *cache = m_doc->effectScriptRunner()->cache();
    QLCPalette *look = new QLCPalette(QLCPalette::Effect, m_doc);
    QVERIFY(m_doc->addPalette(look));
    LookEditor ed(m_doc);
    ed.setPalette(look->id());
    EffectBrowser *browser = ed.m_effectBrowser;
    QVERIFY(browser != nullptr);
    for (const QString &name : { QString("Catch"), QString("Color Catch") })
    {
        const QString path = cache->scriptPath(name);
        QVERIFY2(!path.isEmpty(), qPrintable(name));
        const EffectBrowser::Preview first = browser->previewFrame(path);
        QCOMPARE(first.kind, EffectBrowser::Preview::Lights);
        QCOMPARE(first.lights.size(), 16);
        QSet<QRgb> shades;
        for (const QColor &c : first.lights)
            shades << c.rgb();
        QVERIFY2(shades.size() > 1, qPrintable(name + ": every light alike"));
        QTRY_VERIFY(browser->previewFrame(path).lights != first.lights);
    }
}

/* Rewind on lights and a hazer: it plays back the lights, and says so; on the
   hazer alone it isn't offered, and says why. */
void EffectFit_Test::rewindRunsOnLightsOnly()
{
    Fixture *par = kind(m_doc, "par"), *mover = kind(m_doc, "mover"), *hazer = kind(m_doc, "dimmer");
    QVERIFY(par && mover && hazer);
    hazer->setBehaviourSetting(Fixture::HazardRunningBehaviour);
    for (const QString &name : { QString("Rewind"), QString("Freeze"), QString("Stutter"), QString("Echo") })
    {
        const EffectFit::Need need = needOf(m_doc, name);
        QCOMPARE(need.types, QStringList("tape"));
        EffectFit::Result r = EffectFit::fit(need, EffectFit::targetsOf(m_doc, { par->id(), mover->id(), hazer->id() }));
        QVERIFY(r.fits);
        QCOMPARE(r.runsOn, 2);
        QCOMPARE(r.of, 3);
        QVERIFY2(r.why.contains("stay live"), qPrintable(r.why));
        r = EffectFit::fit(need, EffectFit::targetsOf(m_doc, { hazer->id() }));
        QVERIFY(!r.fits);
        QVERIFY2(r.why.contains("never played back"), qPrintable(r.why));
        const EffectScriptCache *cache = m_doc->effectScriptRunner()->cache();
        QCOMPARE(EffectScriptCache::browserTab(cache->scriptMeta(name)), QString("Time"));
        QVERIFY(EffectScriptCache::browserTabOrder().contains("Time"));
    }
}

/* Their previews in the effect list: a light runs left to right; Rewind sends
   it back, Freeze holds it, Stutter repeats it, Echo has more than one. */
void EffectFit_Test::rewindPreviewsAShowRunBackwards()
{
    EffectScriptCache *cache = m_doc->effectScriptRunner()->cache();
    QLCPalette *look = new QLCPalette(QLCPalette::Effect, m_doc);
    QVERIFY(m_doc->addPalette(look));
    LookEditor ed(m_doc);
    ed.setPalette(look->id());
    EffectBrowser *browser = ed.m_effectBrowser;
    QVERIFY(browser != nullptr);
    // Where the light is at @p t: the middle of what is lit; -1 dark.
    const auto at = [&](const QString &name, double t, int *lit = nullptr) {
        const EffectBrowser::Preview pv = browser->previewFrame(cache->scriptPath(name), t);
        double sum = 0.0, where = 0.0;
        int n = 0;
        for (int i = 0; i < pv.lights.size(); ++i)
        {
            const double v = qMax(0, qMax(pv.lights[i].red(), qMax(pv.lights[i].green(), pv.lights[i].blue())) - 34);
            sum += v;
            where += v * i;
            n += v > 20;
        }
        if (lit != nullptr)
            *lit = n;
        return sum > 0.0 ? where / sum : -1.0;
    };
    // Pressed 2.2 s in, with the light 7 lights along; 2.4 s of it.
    for (const QString &name : { QString("Rewind"), QString("Freeze"), QString("Stutter") })
        QVERIFY2(at(name, 2.1) > at(name, 1.9) + 1.0, qPrintable(name + ": the show first"));
    QVERIFY(at("Rewind", 2.4) < at("Rewind", 2.25) - 1.0);
    QVERIFY(qAbs(at("Freeze", 2.3) - at("Freeze", 4.5)) < 0.01);
    QVERIFY(at("Stutter", 2.6) > at("Stutter", 2.3) + 1.0);
    QVERIFY(qAbs(at("Stutter", 2.3) - at("Stutter", 2.8)) < 0.1);
    int echoes = 0, plain = 0;
    at("Echo", 2.1, &echoes);
    at("Rewind", 2.1, &plain);
    QVERIFY2(echoes > plain + 1, qPrintable(QString("%1 lit, %2 without").arg(echoes).arg(plain)));
}

/* An effect that measures from where it starts has a preview too: a Ring runs
   out from the middle of the row, dark on both sides of it. */
void EffectFit_Test::ringPreviewsItsRingGoingOut()
{
    LookEditor ed(m_doc);
    QLCPalette *look = new QLCPalette(QLCPalette::Effect, m_doc);
    QVERIFY(m_doc->addPalette(look));
    ed.setPalette(look->id());
    EffectBrowser *browser = ed.m_effectBrowser;
    QVERIFY(browser != nullptr);
    const QString path = m_doc->effectScriptRunner()->cache()->scriptPath("Ring");
    QVERIFY(!path.isEmpty());
    QSet<int> out;          // how far from the middle the brightest was
    bool dark = false;
    QTRY_VERIFY_WITH_TIMEOUT([&]() {
        const QVector<QColor> l = browser->previewFrame(path).lights;
        const int half = int(l.size()) / 2;
        int at = half;
        for (int i = half; i < l.size(); ++i)
            if (l.at(i).value() > l.at(at).value())
                at = i;
        if (half > 0 && l.at(at).value() > 60)
        {
            out << at - half;
            dark = dark || l.at(half).value() < 10 || l.last().value() < 10;
        }
        return out.size() >= 4 && dark;
    }(), 6000);
}

void EffectFit_Test::noTargetsListsEverything()
{
    const EffectFit::Targets none = EffectFit::targetsOf(m_doc, QList<quint32>());
    QVERIFY(!none.known());
    for (const QString &n : { QString("Diamond"), QString("Gobo Chase"), QString("Matrix Bars") })
        QVERIFY(EffectFit::fit(needOf(m_doc, n), none).fits);
    QVERIFY(EffectFit::fit(EffectFit::wledNeed(), none).fits);
}

void EffectFit_Test::searchHidesWhatDoesNotFit()
{
    Fixture *lantern = kind(m_doc, "wled");     // a WLED in the show, not in this look
    QVERIFY(lantern != nullptr);
    Fixture *par = kind(m_doc, "par");
    QVERIFY(par != nullptr);
    Scene *scene = new Scene(m_doc);
    scene->addFixture(par->id());
    m_doc->addFunction(scene);
    QLCPalette *look = new QLCPalette(QLCPalette::Effect, m_doc);
    look->setName("Look");
    QVERIFY(m_doc->addPalette(look));

    LookEditor ed(m_doc);
    ed.setContextScene(scene);
    ed.setPalette(look->id());
    EffectBrowser *browser = ed.m_effectBrowser;
    QVERIFY(browser != nullptr);
    QVERIFY(browser->targets().known());
    QVERIFY(!browser->wledTargets());

    auto find = [browser](const QString &text, const QString &category) {
        browser->search()->setText(text);
        QStringList out;
        for (int i = 0; i < browser->list()->count(); ++i)
        {
            const int e = browser->list()->item(i)->data(Qt::UserRole + 10).toInt();
            if (browser->m_entries.at(e).category == category)
                out << browser->list()->item(i)->text();
        }
        return out;
    };

    QVERIFY(browser->tabNames().indexOf("WLED") < 0);      // the whole tab is gone
    QVERIFY(find("chase", "WLED").isEmpty());

    // Nor WLED's ports (scripts that say effect.wled): not under Color, not by name.
    EffectScriptCache *cache = m_doc->effectScriptRunner()->cache();
    auto wledDerived = [&]() {
        QStringList out;
        for (int i = 0; i < browser->list()->count(); ++i)
        {
            const int e = browser->list()->item(i)->data(Qt::UserRole + 10).toInt();
            const EffectBrowser::Entry &en = browser->m_entries.at(e);
            if (en.category == "WLED" || !cache->scriptMeta(en.name).wled.isEmpty())
                out << en.name;
        }
        return out;
    };
    QVERIFY(!cache->scriptMeta("WLED Aurora").wled.isEmpty());       // it is a port
    QVERIFY(find("aurora", "Color").isEmpty());
    // (the RGB Matrix library has its own, plain "Aurora": that one may show)
    QVERIFY2(wledDerived().isEmpty(), qPrintable(wledDerived().join(", ")));
    browser->search()->setText(QString());
    browser->tabs()->setCurrentIndex(browser->tabNames().indexOf("Color"));
    QVERIFY(browser->list()->count() > 0);
    QVERIFY2(wledDerived().isEmpty(), qPrintable(wledDerived().join(", ")));
    // Show all: they come back (greyed), the port among them.
    browser->showAllButton()->setChecked(true);
    QVERIFY(!find("aurora", "Color").isEmpty());
    browser->showAllButton()->setChecked(false);
    browser->search()->setText(QString());

    // A position effect isn't for a par either.
    QVERIFY(find("diamond", "Movement").isEmpty());

    // Show all: they appear, greyed, with why on hover.
    QVERIFY(!browser->showAllButton()->isHidden());
    browser->showAllButton()->setChecked(true);
    const QStringList wled = find("chase", "WLED");
    QVERIFY(!wled.isEmpty());
    QStringList tips;
    for (int i = 0; i < browser->list()->count(); ++i)
        tips << browser->list()->item(i)->toolTip();
    QVERIFY(tips.join("\n").contains("Needs a WLED device"));
    QVERIFY(!find("diamond", "Movement").isEmpty());

    // Back off: gone again.
    browser->showAllButton()->setChecked(false);
    QVERIFY(find("chase", "WLED").isEmpty());

    // A WLED among the targets: its effects are listed, no toggle needed.
    scene->addFixture(lantern->id());
    ed.setContextScene(scene);
    QVERIFY(browser->wledTargets());
    QVERIFY(!find("chase", "WLED").isEmpty());
}

void EffectFit_Test::theEffectInUseIsNeverDropped()
{
    Fixture *par = kind(m_doc, "par");
    Scene *scene = new Scene(m_doc);
    scene->addFixture(par->id());
    m_doc->addFunction(scene);
    QLCPalette *look = new QLCPalette(QLCPalette::Effect, m_doc);
    look->setName("Look");
    look->setScriptPath(m_doc->effectScriptRunner()->cache()->scriptPath("Diamond"));
    QVERIFY(m_doc->addPalette(look));

    LookEditor ed(m_doc);
    ed.setContextScene(scene);
    ed.setPalette(look->id());
    EffectBrowser *browser = ed.m_effectBrowser;
    browser->search()->setText("diamond");
    QCOMPARE(browser->list()->count(), 1);                   // the one it runs, no others like it
    QCOMPARE(ed.m_effectScriptCombo->currentText().trimmed(), QString("Diamond"));
    QVERIFY(!browser->fitNote()->isHidden());
    QVERIFY2(browser->fitNote()->text().contains("pan/tilt"), qPrintable(browser->fitNote()->text()));
    QCOMPARE(look->scriptPath(), m_doc->effectScriptRunner()->cache()->scriptPath("Diamond"));
}

void EffectFit_Test::colourEffectsRunOnCmyAndWheelMovers()
{
    // The Rivale Profile: CMY and a colour wheel, no red, green or blue.
    Fixture *rivale = kind(m_doc, "mover");
    QVERIFY(rivale != nullptr);
    const EffectFit::Targets t = EffectFit::targetsOf(m_doc, { rivale->id() });
    QVERIFY(!t.fixtures.first().rgb);
    QVERIFY(t.fixtures.first().rgbByProxy);
    for (const QString &n : { QString("Rainbow"), QString("Color Spread"), QString("Color Gradient"),
                              QString("Color Chase"), QString("Spatial Gradient") })
        QVERIFY2(EffectFit::fit(needOf(m_doc, n), t).fits, qPrintable(n));
    // A pixel effect is not for a mover.
    QVERIFY(!EffectFit::fit(needOf(m_doc, "Matrix Bars"), t).fits);

    // A wheel of coloured slots alone is enough; a colour channel with no
    // colours on it (a CTO) is not.
    auto handMade = [this](bool colouredSlots) {
        QLCFixtureDef *def = new QLCFixtureDef();
        def->setManufacturer("Test"); def->setModel(colouredSlots ? "WheelSpot" : "CtoSpot");
        QLCFixtureMode *mode = new QLCFixtureMode(def);
        QLCChannel *pan = new QLCChannel(); pan->setName("Pan"); pan->setPreset(QLCChannel::PositionPan);
        QLCChannel *col = new QLCChannel(); col->setName("Colour"); col->setGroup(QLCChannel::Colour);
        const char *names[] = { "Red", "Blue", "Green" };
        for (int i = 0; i < 3; ++i)
        {
            QLCCapability *cap = new QLCCapability(uchar(i * 10), uchar(i * 10 + 9),
                                                   colouredSlots ? names[i] : "3200K");
            col->addCapability(cap);
        }
        def->addChannel(pan); mode->insertChannel(pan, 0);
        def->addChannel(col); mode->insertChannel(col, 1);
        def->addMode(mode);
        Fixture *f = new Fixture(m_doc);
        f->setFixtureDefinition(def, mode);
        f->setAddress(400 + m_doc->fixtures().size() * 10);
        return m_doc->addFixture(f) ? f : nullptr;
    };
    Fixture *wheel = handMade(true), *cto = handMade(false);
    QVERIFY(wheel && cto);
    QVERIFY(EffectFit::fit(needOf(m_doc, "Rainbow"), EffectFit::targetsOf(m_doc, { wheel->id() })).fits);
    const EffectFit::Result no = EffectFit::fit(needOf(m_doc, "Rainbow"), EffectFit::targetsOf(m_doc, { cto->id() }));
    QVERIFY(!no.fits);
    QVERIFY2(no.why.contains("colour wheel"), qPrintable(no.why));

    // The browser of a look on the Rivale lists Rainbow among the colours.
    Scene *scene = new Scene(m_doc);
    scene->addFixture(rivale->id());
    m_doc->addFunction(scene);
    QLCPalette *look = new QLCPalette(QLCPalette::Effect, m_doc);
    look->setName("Look");
    QVERIFY(m_doc->addPalette(look));
    LookEditor ed(m_doc);
    ed.setContextScene(scene);
    ed.setPalette(look->id());
    EffectBrowser *browser = ed.m_effectBrowser;
    QVERIFY(browser != nullptr);
    QVERIFY(browser->targets().known());
    QVERIFY(!browser->showAllButton()->isChecked());
    browser->search()->setText("rainbow");
    QStringList listed;
    for (int i = 0; i < browser->list()->count(); ++i)
        listed << browser->list()->item(i)->text();
    QVERIFY2(listed.join("|").contains("Rainbow"), qPrintable(listed.join(", ")));
    browser->search()->setText("color spread");
    QVERIFY(browser->list()->count() > 0);
}

namespace
{
/** A browser on a look with no fixtures (everything listed), built-in presets loaded. */
struct IntentRig
{
    explicit IntentRig(Doc *doc)
    {
        doc->effectScriptRunner()->presetCache()->addDirectory(QDir(kRoot + "effectpresets"));
        look = new QLCPalette(QLCPalette::Effect, doc);
        look->setName("Look");
        doc->addPalette(look);
        ed = new LookEditor(doc);
        ed->setPalette(look->id());
        browser = ed->m_effectBrowser;
    }
    ~IntentRig() { delete ed; }
    QStringList found(const QString &text) const
    {
        browser->search()->setText(text);
        QStringList out;
        for (int i = 0; i < browser->list()->count(); ++i)
            out << browser->list()->item(i)->text();
        return out;
    }
    QLCPalette *look = nullptr;
    LookEditor *ed = nullptr;
    EffectBrowser *browser = nullptr;
};
}

void EffectFit_Test::searchFindsIntentNotJustNames()
{
    IntentRig rig(m_doc);
    QVERIFY(rig.browser != nullptr);
    // "breathe" found nothing but the preset by name; now its synonyms too.
    QVERIFY(rig.found("breathe").contains("Breathe"));
    const QStringList pulse = rig.found("pulse");
    QVERIFY2(pulse.contains("Breathe"), qPrintable(pulse.join(", ")));
    QVERIFY(rig.found("breathe").contains("Amber Pulse"));
    // "circle" finds the circle effects and the ones that draw one.
    const QStringList circle = rig.found("circle");
    QVERIFY2(circle.contains("Stage Shape"), qPrintable(circle.join(", ")));
    QVERIFY2(circle.contains("Orbit"), qPrintable(circle.join(", ")));
    // "sky" finds the sun and moon and the aurora.
    const QStringList sky = rig.found("sky");
    QVERIFY2(!sky.isEmpty(), "sky finds nothing");
    // A preset is found by the effect it is made from.
    QVERIFY(rig.found("dimmer phaser").contains("Breathe"));
    // Nonsense still finds nothing.
    QVERIFY(rig.found("zzzqq").isEmpty());
}

void EffectFit_Test::intentChipsFilterTheList()
{
    IntentRig rig(m_doc);
    const QStringList names = { "Fire", "Candle", "Breathe", "Chase", "Strobe", "Circle", "Sweep", "Sky" };
    for (const QString &n : names)
        QVERIFY2(rig.browser->intentChip(n) != nullptr, qPrintable(n));
    rig.browser->search()->setText(QString());
    const int all = rig.browser->list()->count();
    QToolButton *chip = rig.browser->intentChip("Circle");
    chip->click();
    QStringList got;
    for (int i = 0; i < rig.browser->list()->count(); ++i)
        got << rig.browser->list()->item(i)->text();
    QVERIFY2(got.contains("Stage Shape") && got.contains("Orbit"), qPrintable(got.join(", ")));
    QVERIFY(got.count() < all);
    // One at a time; clicking again lets go.
    rig.browser->intentChip("Strobe")->click();
    QVERIFY(!chip->isChecked());
    QVERIFY(rig.browser->list()->count() < all);
    rig.browser->intentChip("Strobe")->click();
    QCOMPARE(rig.browser->list()->count(), all);
    // Each chip says when to use it.
    for (const QString &n : names)
        QVERIFY(rig.browser->intentChip(n)->toolTip().startsWith("Use when"));
}

void EffectFit_Test::stageShapeSizeIsALengthAndCandlelightIsRenamed()
{
    EffectScript script;
    QVERIFY(script.load(kRoot + "effectscripts/stage-shape.js"));
    bool sawSize = false;
    for (const EffectScript::ParamDef &pd : script.paramDefs())
        if (pd.name == "size" || pd.name == "height")
        {
            QCOMPARE(pd.unit, QString("cm"));    // units-ok: the script parameter's unit key
            QVERIFY(!pd.description.contains("metre"));
            sawSize = sawSize || pd.name == "size";
        }
    QVERIFY(sawSize);
    m_doc->effectScriptRunner()->presetCache()->addDirectory(QDir(kRoot + "effectpresets"));
    QVERIFY(m_doc->effectScriptRunner()->presetCache()->preset("Candlelight").name.isEmpty());
    QVERIFY(!m_doc->effectScriptRunner()->presetCache()->preset("Candle Glow (slow)").name.isEmpty());
}

void EffectFit_Test::shots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        return;                             // pictures only on request
    QDir().mkpath(dir);
    const QSize sizes[] = { QSize(1024, 640), QSize(1280, 800), QSize(1920, 1080) };
    struct Group { const char *name; QStringList fixtures; };
    const Group groups[] = {
        { "movinghead", { "mover", "mover", "mover", "mover" } },
        { "par", { "par", "par", "par", "par" } },
        { "wled", { "wled", "wled" } },
        { "freespin", { "spinner", "spinner", "twoarm", "par" } },
    };
    for (const Group &g : groups)
    {
        cleanup();
        init();                             // a show of its own for each
        Scene *scene = new Scene(m_doc);
        for (const QString &k : g.fixtures)
        {
            Fixture *f = kind(m_doc, k);
            QVERIFY(f != nullptr);
            scene->addFixture(f->id());
        }
        m_doc->addFunction(scene);
        QLCPalette *look = new QLCPalette(QLCPalette::Effect, m_doc);
        look->setName("Look");
        QVERIFY(m_doc->addPalette(look));
        LookEditor ed(m_doc);
        ed.setContextScene(scene);
        ed.setPalette(look->id());
        EffectBrowser *browser = ed.m_effectBrowser;
        for (const QSize &sz : sizes)
            for (int all = 1; all >= 0; --all)
            {
                browser->showAllButton()->setChecked(all == 1);
                ed.openEffectPicker();
                // Free Spin is a movement effect: show it where it is listed.
                if (QString(g.name) == QLatin1String("freespin"))
                    browser->search()->setText(QStringLiteral("spin"));
                ed.m_effectPicker->resize(sz);
                QApplication::processEvents();
                QTest::qWait(250);
                const QString file = QString("%1/%2-%3-%4x%5.png").arg(dir, g.name, all ? "before" : "after")
                                         .arg(sz.width()).arg(sz.height());
                QVERIFY(ed.m_effectPicker->grab().save(file));
                ed.closeEffectPicker(true);
            }
    }
}

void EffectFit_Test::everyEffectSaysItsWholeDescription()
{
    // What JavaScript makes of each string is what the lists must show.
    EffectScriptCache *cache = m_doc->effectScriptRunner()->cache();
    QJSEngine js;
    int checked = 0;
    const QRegularExpression line(QStringLiteral("^\\s*effect\\.(name|description|notes)\\s*=\\s*([^;]*(?:;(?!\\s*$)[^;]*)*);\\s*$"),
                                  QRegularExpression::MultilineOption);
    const QFileInfoList files = QDir(kRoot + "effectscripts").entryInfoList({ "*.js" }, QDir::Files);
    for (const QFileInfo &fi : files)
    {
        QFile f(fi.filePath());
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QString src = QString::fromUtf8(f.readAll());
        QHash<QString, QString> said;
        QRegularExpressionMatchIterator it = line.globalMatch(src);
        while (it.hasNext())
        {
            const QRegularExpressionMatch m = it.next();
            const QJSValue v = js.evaluate(m.captured(2));
            if (!v.isError() && v.isString() && !said.contains(m.captured(1)))
                said[m.captured(1)] = v.toString();
        }
        const EffectScriptCache::ScriptMeta meta = cache->scriptMeta(said.value("name"));
        if (QFileInfo(meta.path).fileName() != fi.fileName())
            continue;                   // two of one name: the other one's
        QCOMPARE(meta.description, said.value("description"));
        QCOMPARE(meta.notes, said.value("notes"));
        ++checked;
    }
    QVERIFY2(checked > 200, qPrintable(QString::number(checked)));
    QVERIFY(cache->scriptMeta("Palette Steps").description.contains("the look's colour palettes"));
}

void EffectFit_Test::aTabNamedWithAnAmpersandShowsIt()
{
    QLCPalette *look = new QLCPalette(QLCPalette::Effect, m_doc);
    look->setName("Look");
    QVERIFY(m_doc->addPalette(look));
    LookEditor ed(m_doc);
    ed.setPalette(look->id());
    EffectBrowser *browser = ed.m_effectBrowser;
    QVERIFY(browser != nullptr);
    const int tab = browser->tabNames().indexOf("Sound & MIDI");
    QVERIFY2(tab > 0, qPrintable(browser->tabNames().join(" | ")));
    // One & in the text is a shortcut's underline; two are the character.
    QCOMPARE(browser->tabs()->tabText(tab), QString("Sound && MIDI"));
    browser->tabs()->setCurrentIndex(tab);
    QVERIFY(browser->list()->count() > 0);
    browser->reload();
    QCOMPARE(browser->tabs()->currentIndex(), tab);         // still open there
}

void EffectFit_Test::aFileTooBigForAScriptIsLeftAlone()
{
    QTemporaryDir dir;
    const QByteArray script = "(function() { return { tick: function() { return [{ gobo: 1 }]; } }; })()\n";
    const auto write = [&dir](const QString &name, const QByteArray &text) {
        QFile f(dir.filePath(name));
        return f.open(QIODevice::WriteOnly) && f.write(text) == text.size();
    };
    QVERIFY(write("script.js", script));
    QVERIFY(write("big.js", script + QByteArray(3 * 1024 * 1024, ' ')));

    QVERIFY(EffectFit::scriptNeed({}, dir.filePath("script.js")).gobo);
    QVERIFY(!EffectFit::scriptNeed({}, dir.filePath("big.js")).gobo);

    const auto save = [](const EffectScriptEditor &editor) -> QPushButton * {
        for (QPushButton *b : editor.findChildren<QPushButton *>())
        {
            if (b->text() == "Save")
                return b;
        }
        return nullptr;
    };
    EffectScriptEditor small(dir.filePath("script.js"), m_doc);
    QCOMPARE(small.findChild<QPlainTextEdit *>()->toPlainText().toUtf8(), script);
    QVERIFY(save(small) != nullptr && save(small)->isEnabled());

    EffectScriptEditor big(dir.filePath("big.js"), m_doc);
    QVERIFY(big.findChild<QPlainTextEdit *>()->toPlainText().isEmpty());
    QVERIFY(save(big) != nullptr);
    save(big)->click();
    QCOMPARE(QFileInfo(dir.filePath("big.js")).size(), qint64(script.size() + 3 * 1024 * 1024));
}

QTEST_MAIN(EffectFit_Test)
