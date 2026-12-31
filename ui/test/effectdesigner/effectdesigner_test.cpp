/*
  Q Light Controller Plus - Test Unit
  effectdesigner_test.cpp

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
#include "../common/fixtureeditor.h"
#include <QApplication>
#include <QMenu>
#include <QSplitter>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QTreeWidget>
#include <QPushButton>
#include <QComboBox>
#include <QStyleOptionComboBox>
#include <QStyle>
#include <QStyleFactory>
#include <QProxyStyle>
#include <QRegularExpression>
#include <QDirIterator>
#include <QTabWidget>
#include <QTabBar>
#include <QtMath>
#include <QLabel>
#include <QPointer>
#include <QPainter>
#include <QLineEdit>
#include <QToolButton>
#include <QTreeWidgetItemIterator>
#include <QInputDialog>
#include <QMessageBox>
#include <QColorDialog>
#include <QBuffer>
#include <QtTest>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#include "showtreeview.h"
#include "mastertimer.h"
#include "effectinstance.h"
#include "effectscriptrunner.h"
#undef private
#include "effectdesigner_test.h"
#include "app.h"
#include "apputil.h"
#include "effectdesigner.h"
#include "effectspage.h"
#include "programmingmanager.h"
#include "workbench.h"
#include "programmingoutline.h"
#include "treecuestack.h"
#include "paletteops.h"
#include "rgbmatrix.h"
#include "effectbrowser.h"
#include "controlsurfaceswindow.h"
#include "effectfit.h"
#include "shrinkablebar.h"
#include "lookeditor.h"
#include "contextmenus.h"
#include "efxeditor.h"
#include "showtreecontroller.h"
#include "effectscriptrunner.h"
#include "effectscriptcache.h"
#include "effectpresetcache.h"
#include "functionparent.h"
#include "qlcfixturedef.h"
#include "fixturegroup.h"
#include "collection.h"
#include "qlcpalette.h"
#include "fixture.h"
#include "scene.h"
#include "efx.h"
#include "doc.h"

using namespace ShowTree;

void EffectDesigner_Test::initTestCase()
{
    // Presets are written under the user's folder: a throwaway one here.
    QVERIFY(m_home.isValid());
    qputenv("HOME", m_home.path().toUtf8());
}

void EffectDesigner_Test::init()
{
    m_doc = new Doc(this);
    m_doc->effectScriptRunner()->cache()->addDirectory(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts"));
    m_fixtures.clear();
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
    m_doc->resetModified();
}

void EffectDesigner_Test::cleanup()
{
    for (Function *f : m_doc->functions())
        f->stop(FunctionParent::master());
    delete m_doc;
    m_doc = nullptr;
}

FixtureGroup *EffectDesigner_Test::group(const QString &name, int from, int count)
{
    FixtureGroup *g = new FixtureGroup(m_doc);
    g->setName(name);
    m_doc->addFixtureGroup(g);
    for (int i = from; i < from + count; ++i)
        g->assignFixture(m_fixtures[i]);
    return g;
}

static QLCPalette *effectPalette(Doc *doc, const QString &name, const QString &script)
{
    QLCPalette *p = new QLCPalette(QLCPalette::Effect, doc);
    p->setName(name);
    p->setScriptPath(doc->effectScriptRunner()->cache()->scriptPath(script));
    doc->addPalette(p);
    return p;
}

void EffectDesigner_Test::theDesignerHasFrontAndBehindSwatches()
{
    FixtureGroup *towers = group("Towers", 0, 3);
    QLCPalette *fs = effectPalette(m_doc, "Fire Spread", "Fire Spread");
    QVERIFY(fs != nullptr);
    EffectDesigner ed(m_doc);
    ed.setTryOnGroups({ towers->id() });
    ed.setEffect(fs->id());
    LookEditor *le = ed.lookEditor();
    QVERIFY(le != nullptr);
    QComboBox *colours = le->findChild<QComboBox *>("effectParam_colours");
    QVERIFY2(colours != nullptr, "no Colours setting in the designer");
    colours->setCurrentIndex(1);
    auto line = [le]() {
        QLabel *l = le->findChild<QLabel *>("effectColourSource");
        return l != nullptr && !l->isHidden() ? l->text() : QString();
    };
    QVERIFY2(line().contains("none set"), qPrintable(line()));
    auto pick = [](QAbstractButton *b, const QColor &c) {
        QTimer::singleShot(0, [c]() {
            for (QWidget *w : QApplication::topLevelWidgets())
                if (QColorDialog *d = qobject_cast<QColorDialog *>(w))
                {
                    d->setCurrentColor(c);
                    d->accept();
                }
        });
        b->click();
    };
    auto swatch = [le](const char *name) { return le->findChild<QPushButton *>(name); };
    QVERIFY(swatch("effectColourFront") != nullptr && swatch("effectColourBehind") != nullptr);
    QVERIFY(swatch("effectColourFront")->text().startsWith("+"));

    pick(swatch("effectColourFront"), QColor("#00ff00"));
    QCOMPARE(ed.ownLooks().size(), 1);
    QCOMPARE(m_doc->palette(ed.ownLooks().at(0))->colorValue(), QColor("#00ff00"));
    QVERIFY2(line().contains("the 1 Colour look under this effect"),
             qPrintable(line()));
    QVERIFY(!swatch("effectColourFront")->text().startsWith("+"));

    pick(swatch("effectColourBehind"), QColor("#ff0000"));
    QCOMPARE(ed.ownLooks().size(), 2);
    QCOMPARE(m_doc->palette(ed.ownLooks().at(1))->colorValue(), QColor("#ff0000"));
    QVERIFY2(line().contains("the 2 Colour looks under this effect"),
             qPrintable(line()));
    // What the designer hands back to the cue.
    QCOMPARE(ed.ownLooks().size(), 2);
}

static const Scene *layerScene(Doc *doc, quint32 cueId)
{
    const Collection *coll = qobject_cast<Collection *>(doc->function(doc->showTree()->cue(cueId)->collection));
    return coll == nullptr || coll->functions().isEmpty() ? nullptr
                                                          : qobject_cast<Scene *>(doc->function(coll->functions().first()));
}

void EffectDesigner_Test::frontAndBehindSurviveSaveAndLoad()
{
    FixtureGroup *towers = group("Towers", 0, 3);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    Target t;
    t.groups << towers->id();
    const quint32 l1 = st->addLayer(c1, t);
    auto pick = [](QAbstractButton *b, const QColor &c) {
        QTimer::singleShot(0, [c]() {
            for (QWidget *w : QApplication::topLevelWidgets())
                if (QColorDialog *d = qobject_cast<QColorDialog *>(w))
                {
                    d->setCurrentColor(c);
                    d->accept();
                }
        });
        b->click();
    };

    quint32 pid = QLCPalette::invalidId();
    QString key;
    {
        EffectDesigner designer(m_doc);
        EffectLayerHost dlg(m_doc, &designer, c1, l1, t);
        EffectDesigner *ed = dlg.designer();
        QVERIFY(ed->pickEffect("Fire Spread"));
        LookEditor *le = ed->lookEditor();
        QComboBox *colours = le->findChild<QComboBox *>("effectParam_colours");
        QVERIFY(colours != nullptr);
        colours->setCurrentIndex(1);
        pick(le->findChild<QPushButton *>("effectColourFront"), QColor("#00ff00"));
        pick(le->findChild<QPushButton *>("effectColourBehind"), QColor("#ff0000"));
        QCOMPARE(ed->ownLooks().size(), 2);
        // Its own row shows both.
        QComboBox *c1box = ed->findChild<QComboBox *>("edOwnColour");
        QComboBox *c2box = ed->findChild<QComboBox *>("edOwnColour2");
        QVERIFY(c1box != nullptr && c2box != nullptr);
        QVERIFY(c2box->isVisibleTo(ed));
        QCOMPARE(c1box->currentData().toUInt(), ed->ownLooks().at(0));
        QCOMPARE(c2box->currentData().toUInt(), ed->ownLooks().at(1));
        pid = ed->keepOneOff();
        key = effectKey(st->effectKind(m_doc->palette(pid)));
    }
    QVERIFY(m_doc->palette(pid) != nullptr);
    const QList<quint32> own = st->cue(c1)->layer(l1)->look(key)->own;
    QCOMPARE(own.size(), 2);
    QCOMPARE(m_doc->palette(own.at(0))->colorValue(), QColor("#00ff00"));
    QCOMPARE(m_doc->palette(own.at(1))->colorValue(), QColor("#ff0000"));

    // Saved with the show and loaded again.
    QByteArray xml;
    {
        QBuffer buffer(&xml);
        buffer.open(QIODevice::WriteOnly);
        QXmlStreamWriter w(&buffer);
        w.writeStartDocument();
        m_doc->saveXML(&w);
        w.writeEndDocument();
    }
    Doc *other = new Doc(this);
    other->effectScriptRunner()->cache()->addDirectory(QDir(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts"));
    {
        QXmlStreamReader r(xml);
        r.readNextStartElement();
        QVERIFY(other->loadXML(r, false));
    }
    ShowTreeController *ost = other->showTree();
    const Look *loaded = ost->cue(c1)->layer(l1)->look(key);
    QVERIFY(loaded != nullptr);
    QCOMPARE(loaded->own, own);
    QCOMPARE(other->palette(own.at(0))->colorValue(), QColor("#00ff00"));
    QCOMPARE(other->palette(own.at(1))->colorValue(), QColor("#ff0000"));
    QCOMPARE(other->palette(loaded->palettes.first())->effectParamValues().value("colours"), 1.0);

    // Reopened: both are in the designer's Its own row and the swatches.
    {
        EffectDesigner designer(other);
        EffectLayerHost dlg(other, &designer, c1, l1, t, key);
        EffectDesigner *ed = dlg.designer();
        QCOMPARE(ed->ownLooks(), own);
        QCOMPARE(ed->findChild<QComboBox *>("edOwnColour")->currentData().toUInt(), own.at(0));
        QCOMPARE(ed->findChild<QComboBox *>("edOwnColour2")->currentData().toUInt(), own.at(1));
        LookEditor *le = ed->lookEditor();
        QVERIFY2(le->findChild<QPushButton *>("effectColourFront")->property("colour").toString() == "#00ff00",
                 "Front swatch");
        QVERIFY2(le->findChild<QPushButton *>("effectColourBehind")->property("colour").toString() == "#ff0000",
                 "Behind swatch");
    }

    // What plays: the fire's colours are the front, then the backfill.
    const Scene *played = layerScene(other, c1);
    QVERIFY(played != nullptr);
    QList<QColor> use;
    double dim = 1.0;
    EffectInstance::sceneLookColours(other, played->id(), loaded->palettes.first(), use, dim);
    QCOMPARE(use.size(), 2);
    QCOMPARE(use.at(0), QColor("#00ff00"));
    QCOMPARE(use.at(1), QColor("#ff0000"));
    delete other;
}

void EffectDesigner_Test::aNewEffectOnTheBenchSavesAsAPalette()
{
    FixtureGroup *towers = group("Towers", 0, 3);
    const int palettes = m_doc->palettes().count();
    const int functions = m_doc->functions().count();
    m_doc->resetModified();             // as if just saved

    EffectDesigner ed(m_doc);
    ed.setTryOnGroups({ towers->id() });
    QVERIFY(ed.isBench());
    ed.setEffect(QLCPalette::invalidId());

    // A draft: a one-off nobody lists, played by a hidden scene on the bench.
    QLCPalette *draft = ed.draft();
    QVERIFY(draft != nullptr);
    QVERIFY(m_doc->showTree()->isInlinePalette(draft->id()));
    const Scene *preview = qobject_cast<Scene *>(m_doc->function(ed.previewSceneId()));
    QVERIFY(preview != nullptr);
    QVERIFY(!preview->isVisible());
    QCOMPARE(preview->fixtureGroups(), QList<quint32>({ towers->id() }));
    QCOMPARE(preview->palettes(), QList<quint32>({ draft->id() }));
    QVERIFY(!m_doc->isModified());
    QVERIFY(ed.effectName().isEmpty());
    QVERIFY(!ed.findChild<QPushButton *>("edSavePalette")->isEnabled());   // nothing picked yet
    QVERIFY(ed.findChild<QPushButton *>("edKeep")->isHidden());           // no layer: no one-off

    // Picked in the browser: the draft runs it.
    QVERIFY(ed.pickEffect("Dimmer Phaser"));
    QVERIFY(draft->scriptPath().endsWith("dimmer-phaser.js"));
    QCOMPARE(ed.effectName(), QString("Dimmer Phaser"));
    QVERIFY(ed.isModified());
    QVERIFY(ed.findChild<QPushButton *>("edSavePalette")->isEnabled());

    QSignalSpy chosen(&ed, &EffectDesigner::effectChosen);
    const quint32 pid = ed.saveAsPalette("Phaser Towers");
    QCOMPARE(pid, draft->id());
    QCOMPARE(chosen.count(), 1);
    QCOMPARE(chosen.first().at(2).value<EffectDesigner::Outcome>(), EffectDesigner::NewPalette);
    // Named and filed as the show's palettes are; no longer a one-off.
    QVERIFY(!m_doc->showTree()->isInlinePalette(pid));
    QCOMPARE(m_doc->palette(pid)->name(), QString("Phaser Towers"));
    QCOMPARE(m_doc->palette(pid)->path(), m_doc->showTree()->suggestPaletteFolder(QLCPalette::Effect));
    QVERIFY(m_doc->showTree()->canUndo());
    // The preview is gone; only the palette stays.
    QCOMPARE(ed.previewSceneId(), Function::invalidId());
    QCOMPARE(ed.draftId(), QLCPalette::invalidId());
    QCOMPARE(m_doc->functions().count(), functions);
    QCOMPARE(m_doc->palettes().count(), palettes + 1);
}

void EffectDesigner_Test::theDesignerSetsHowAnEffectRuns()
{
    FixtureGroup *towers = group("Towers", 0, 3);
    EffectDesigner ed(m_doc);
    ed.setTryOnGroups({ towers->id() });
    ed.setEffect(QLCPalette::invalidId());
    QCOMPARE(ed.findChild<QPushButton *>("edSavePalette")->text(), QString("Save in This Show…"));
    QVERIFY(ed.pickEffect("Dimmer Phaser"));
    QComboBox *runs = ed.findChild<QComboBox *>("effectRuns");
    QVERIFY(runs != nullptr);
    QCOMPARE(runs->currentText(), QString("Loop"));
    runs->setCurrentIndex(1);                       // Once
    QCOMPARE(ed.draft()->effectParamValues().value("__runs"), 1.0);
}

void EffectDesigner_Test::cancelLeavesNoTrace()
{
    group("Towers", 0, 3);
    const int palettes = m_doc->palettes().count();
    const int functions = m_doc->functions().count();
    m_doc->resetModified();             // as if just saved
    {
        EffectDesigner ed(m_doc);
        ed.setEffect(QLCPalette::invalidId());
        QVERIFY(ed.pickEffect("Dimmer Phaser"));
        QCOMPARE(m_doc->functions().count(), functions + 1);
        QSignalSpy cancelled(&ed, &EffectDesigner::cancelled);
        ed.cancel();
        QCOMPARE(cancelled.count(), 1);
        QCOMPARE(m_doc->palettes().count(), palettes);
        QCOMPARE(m_doc->functions().count(), functions);

        // And going away mid-design does the same.
        ed.setEffect(QLCPalette::invalidId());
        QVERIFY(ed.pickEffect("Dimmer Phaser"));
    }
    QCOMPARE(m_doc->palettes().count(), palettes);
    QCOMPARE(m_doc->functions().count(), functions);
    QVERIFY(!m_doc->isModified());
}

void EffectDesigner_Test::thePreviewPlaysOnlyInDesignOnScreen()
{
    FixtureGroup *towers = group("Towers", 0, 3);
    EffectDesigner ed(m_doc);
    ed.setTryOnGroups({ towers->id() });
    ed.setEffect(QLCPalette::invalidId());
    QVERIFY(ed.pickEffect("Dimmer Phaser"));
    QVERIFY(!ed.isPreviewing());                  // not on screen
    ed.resize(1100, 700);
    ed.show();
    QVERIFY(QTest::qWaitForWindowExposed(&ed));
    QVERIFY(ed.isPreviewing());
    QVERIFY2(ed.previewText().contains("On the rig"), qPrintable(ed.previewText()));
    QVERIFY(m_doc->effectScriptRunner()->failures().value(ed.draftId()).isEmpty());

    m_doc->setMode(Doc::Operate);
    QTRY_VERIFY(!ed.isPreviewing());
    QVERIFY(ed.previewText().startsWith("Live"));
    m_doc->setMode(Doc::Design);
    QTRY_VERIFY(ed.isPreviewing());
    ed.hide();
    QTRY_VERIFY(!ed.isPreviewing());
    ed.cancel();
}

void EffectDesigner_Test::keepOnALayerMakesAOneOff()
{
    FixtureGroup *towers = group("Towers", 0, 3);
    QLCPalette *full = new QLCPalette(QLCPalette::Dimmer, m_doc);
    full->setName("Full");
    full->setValue(255);
    m_doc->addPalette(full);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "Announcer");
    Target t;
    t.groups << towers->id();
    const quint32 l1 = st->addLayer(c1, t);
    st->setLayerLook(c1, l1, st->lookForPalette(full->id()));
    st->clearUndo();

    EffectDesigner designer(m_doc);
    EffectLayerHost dlg(m_doc, &designer, c1, l1, t);
    EffectDesigner *ed = dlg.designer();
    QVERIFY(!ed->isBench());
    QCOMPARE(ed->targetGroups(), QList<quint32>({ towers->id() }));
    QVERIFY(!ed->findChild<QPushButton *>("edKeep")->isHidden());
    // The layer's Dimmer plays under it in the preview.
    const Scene *preview = qobject_cast<Scene *>(m_doc->function(ed->previewSceneId()));
    QCOMPARE(preview->palettes(), QList<quint32>({ full->id(), ed->draftId() }));

    QVERIFY(ed->pickEffect("Dimmer Phaser"));
    const quint32 pid = ed->keepOneOff();
    QVERIFY(pid != QLCPalette::invalidId());
    QVERIFY(st->isInlinePalette(pid));
    QVERIFY2(m_doc->palette(pid)->name().startsWith("Dimmer Phaser · 1 Announcer"),
             qPrintable(m_doc->palette(pid)->name()));
    const QString key = effectKey(st->effectKind(m_doc->palette(pid)));
    const Look *look = st->cue(c1)->layer(l1)->look(key);
    QVERIFY(look != nullptr);
    QCOMPARE(look->palettes, QList<quint32>({ pid }));
    // The layer's scene plays it, the preview is gone, one undo step.
    QVERIFY(layerScene(m_doc, c1)->palettes().contains(pid));
    QCOMPARE(m_doc->function(ed->previewSceneId()), nullptr);
    QVERIFY(st->canUndo());
    QVERIFY(st->undoText().contains("Design effect"));
    QVERIFY(st->undo());
    QCOMPARE(st->cue(c1)->layer(l1)->look(key), nullptr);
    QVERIFY(!st->canUndo());
}

void EffectDesigner_Test::aLayersOneOffIsEditedInPlace()
{
    FixtureGroup *towers = group("Towers", 0, 3);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    Target t;
    t.groups << towers->id();
    const quint32 l1 = st->addLayer(c1, t);
    quint32 first;
    {
        EffectDesigner designer(m_doc);
        EffectLayerHost dlg(m_doc, &designer, c1, l1, t);
        QVERIFY(dlg.designer()->pickEffect("Dimmer Phaser"));
        first = dlg.designer()->keepOneOff();
    }
    const int palettes = m_doc->palettes().count();
    const QString key = effectKey(st->effectKind(m_doc->palette(first)));
    {
        EffectDesigner designer(m_doc);
        EffectLayerHost dlg(m_doc, &designer, c1, l1, t, key);
        EffectDesigner *ed = dlg.designer();
        QCOMPARE(ed->originalId(), first);
        QCOMPARE(dlg.previousLook().palettes, QList<quint32>({ first }));
        QVERIFY(ed->draftId() != first);            // a copy, while designing
        QCOMPARE(ed->draft()->scriptPath(), m_doc->palette(first)->scriptPath());
        ed->draft()->setEffectParamValue("speed", 7);
        QCOMPARE(ed->keepOneOff(), first);
    }
    QCOMPARE(m_doc->palettes().count(), palettes);   // no second one-off
    QCOMPARE(m_doc->palette(first)->effectParamValues().value("speed"), 7.0);
    QCOMPARE(st->cue(c1)->layer(l1)->look(key)->palettes, QList<quint32>({ first }));
}

/* "changing settings on an effect in Build while it's playing on the rig
   doesn't alter the impact; it stays the same as when it started": while
   something plays the effect, the designer's edits reach it at once, no
   restart; Cancel puts it back, Update keeps them. */
/* Item 7: "creating an effect in Build (which requires a popup?)": Save
   as palette asks for no name first -- the effect's own, made unique among
   the show's; Build ▸ Effects then starts the rename in place. */
void EffectDesigner_Test::saveAsPaletteAsksNoName()
{
    FixtureGroup *towers = group("Towers", 0, 3);
    QLCPalette *old = effectPalette(m_doc, "Dimmer Phaser", "Dimmer Phaser");
    Q_UNUSED(old)
    EffectDesigner ed(m_doc);
    ed.setTryOnGroups({ towers->id() });
    ed.setEffect(QLCPalette::invalidId());
    QVERIFY(ed.pickEffect("Dimmer Phaser"));
    // A box would block here: noted and closed. Its timer lives only in
    // this test (a stray one closed a later test's question on CI).
    QStringList boxes;
    QTimer watch;
    connect(&watch, &QTimer::timeout, &watch, [&boxes]() {
        if (QWidget *w = modalOrFixtureEditor())
        {
            boxes << QString::fromLatin1(w->metaObject()->className());
            w->close();
        }
    });
    watch.start(50);
    const quint32 pid = ed.saveAsPalette();
    watch.stop();
    QVERIFY2(boxes.isEmpty(), qPrintable(boxes.join(", ")));
    QVERIFY(pid != QLCPalette::invalidId());
    QCOMPARE(m_doc->palette(pid)->name(), QString("Dimmer Phaser 2"));
    QVERIFY(!m_doc->showTree()->isInlinePalette(pid));
}

void EffectDesigner_Test::anEffectPlayingTakesEditsLive()
{
    FixtureGroup *towers = group("Towers", 0, 3);
    QLCPalette *phaser = effectPalette(m_doc, "Phaser", "Dimmer Phaser");
    phaser->setEffectParamValue("speed", 1);
    Scene *scene = new Scene(m_doc);
    scene->setName("Playing");
    m_doc->addFunction(scene);
    scene->addFixtureGroup(towers->id());
    scene->addPalette(phaser->id());
    scene->start(m_doc->masterTimer(), FunctionParent::master());
    for (int i = 0; i < 3; ++i)
        m_doc->masterTimer()->timerTick();
    QTRY_VERIFY(scene->isRunning());
    EffectScriptRunner *runner = m_doc->effectScriptRunner();
    QTRY_VERIFY(runner->instanceForPalette(phaser->id()) != nullptr);
    EffectInstance *inst = runner->instanceForPalette(phaser->id());

    {
        EffectDesigner ed(m_doc);
        ed.setTryOnGroups({ towers->id() });
        ed.setEffect(phaser->id());
        ed.draft()->setEffectParamValue("speed", 3);
        emit ed.lookEditor()->paletteValueChanged(ed.draftId());
        // The playing effect has it now -- the same engine, not restarted.
        QCOMPARE(phaser->effectParamValues().value("speed"), 3.0);
        QCOMPARE(runner->instanceForPalette(phaser->id()), inst);
        QCOMPARE(inst->m_paramValues.value("speed"), 3.0);
        QVERIFY(ed.isModified());
        ed.cancel();
    }
    // Cancelled: as it was.
    QCOMPARE(phaser->effectParamValues().value("speed"), 1.0);
    QCOMPARE(inst->m_paramValues.value("speed"), 1.0);

    {
        EffectDesigner ed(m_doc);
        ed.setTryOnGroups({ towers->id() });
        ed.setEffect(phaser->id());
        ed.draft()->setEffectParamValue("speed", 5);
        emit ed.lookEditor()->paletteValueChanged(ed.draftId());
        QCOMPARE(inst->m_paramValues.value("speed"), 5.0);
        QVERIFY(ed.updateOriginal());
    }
    QCOMPARE(phaser->effectParamValues().value("speed"), 5.0);
    scene->stop(FunctionParent::master());
}

void EffectDesigner_Test::aNamedEffectIsACopyUntilUpdated()
{
    FixtureGroup *towers = group("Towers", 0, 3);
    QLCPalette *phaser = effectPalette(m_doc, "Phaser", "Dimmer Phaser");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    Target t;
    t.groups << towers->id();
    const quint32 l1 = st->addLayer(c1, t);
    st->setLayerLook(c1, l1, st->lookForPalette(phaser->id()));

    EffectDesigner designer(m_doc);
    EffectLayerHost dlg(m_doc, &designer, c1, l1, t);
    EffectDesigner *ed = dlg.designer();
    QCOMPARE(ed->originalId(), phaser->id());
    QPushButton *update = ed->findChild<QPushButton *>("edUpdate");
    QVERIFY(!update->isHidden());
    QVERIFY(update->text().contains("Phaser"));
    QVERIFY(!update->isEnabled());                  // nothing changed yet
    QVERIFY(!ed->isModified());

    // A change is the draft's, not the palette's.
    ed->draft()->setEffectParamValue("speed", 3);
    emit ed->lookEditor()->paletteValueChanged(ed->draftId());
    QVERIFY(ed->isModified());
    QVERIFY(update->isEnabled());
    QVERIFY(!phaser->effectParamValues().contains("speed"));

    QSignalSpy chosen(ed, &EffectDesigner::effectChosen);
    QVERIFY(ed->updateOriginal());
    QCOMPARE(chosen.count(), 1);
    QCOMPARE(chosen.first().at(2).value<EffectDesigner::Outcome>(), EffectDesigner::UpdatedPalette);
    QCOMPARE(phaser->effectParamValues().value("speed"), 3.0);
    QCOMPARE(phaser->name(), QString("Phaser"));
    // The layer still plays it, as it did.
    const QString key = effectKey(st->effectKind(phaser));
    QCOMPARE(st->cue(c1)->layer(l1)->look(key)->palettes, QList<quint32>({ phaser->id() }));
}

/* "How do we stack effects for different things, like both a position and
   an intensity effect?": designed from the layer, another kind goes BESIDE
   the effect there; the same kind replaces it; designed from one effect's
   row, that row's effect is what changes. */
void EffectDesigner_Test::anotherKindGoesBesideTheLayersEffect()
{
    FixtureGroup *towers = group("Towers", 0, 3);
    QLCPalette *chase = effectPalette(m_doc, "Chase", "Color Chase");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    Target t;
    t.groups << towers->id();
    const quint32 l1 = st->addLayer(c1, t);
    st->setLayerLook(c1, l1, st->lookForPalette(chase->id()));
    const QString oldKey = effectKey(st->effectKind(chase));

    quint32 dim = QLCPalette::invalidId();
    {
        EffectDesigner designer(m_doc);
        EffectLayerHost dlg(m_doc, &designer, c1, l1, t);
        QVERIFY(dlg.designer()->pickEffect("Dimmer Phaser"));
        dim = dlg.designer()->keepOneOff();
    }
    const QString newKey = effectKey(st->effectKind(m_doc->palette(dim)));
    QVERIFY2(oldKey != newKey, qPrintable(oldKey));
    // Both on the layer, both in what it plays.
    QVERIFY(st->cue(c1)->layer(l1)->look(oldKey) != nullptr);
    QCOMPARE(st->cue(c1)->layer(l1)->look(oldKey)->palettes, QList<quint32>({ chase->id() }));
    QCOMPARE(st->cue(c1)->layer(l1)->look(newKey)->palettes, QList<quint32>({ dim }));
    QVERIFY(layerScene(m_doc, c1)->palettes().contains(chase->id()));
    QVERIFY(layerScene(m_doc, c1)->palettes().contains(dim));

    // The same kind again, from the layer: it replaces that one only.
    quint32 dim2 = QLCPalette::invalidId();
    {
        EffectDesigner designer(m_doc);
        EffectLayerHost dlg(m_doc, &designer, c1, l1, t);
        QVERIFY(dlg.designer()->pickEffect("Dimmer Phaser"));
        dim2 = dlg.designer()->keepOneOff();
    }
    QCOMPARE(st->cue(c1)->layer(l1)->look(newKey)->palettes, QList<quint32>({ dim2 }));
    QCOMPARE(st->cue(c1)->layer(l1)->look(oldKey)->palettes, QList<quint32>({ chase->id() }));

    // From the colour effect's own row, another kind: that row's effect goes.
    {
        EffectDesigner designer(m_doc);
        EffectLayerHost dlg(m_doc, &designer, c1, l1, t, oldKey);
        QVERIFY(dlg.designer()->pickEffect("Dimmer Phaser"));
        dlg.designer()->keepOneOff();
    }
    QCOMPARE(st->cue(c1)->layer(l1)->look(oldKey), nullptr);
    QVERIFY(m_doc->palette(chase->id()) != nullptr);      // the palette itself stays
}

void EffectDesigner_Test::theEffectsOwnColourIsKept()
{
    FixtureGroup *towers = group("Towers", 0, 3);
    QLCPalette *red = new QLCPalette(QLCPalette::Color, m_doc);
    red->setName("Red");
    red->setValue(QLCPalette::colorToString(Qt::red, QColor(Qt::black)));
    m_doc->addPalette(red);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    Target t;
    t.groups << towers->id();
    const quint32 l1 = st->addLayer(c1, t);

    EffectDesigner designer(m_doc);
    EffectLayerHost dlg(m_doc, &designer, c1, l1, t);
    EffectDesigner *ed = dlg.designer();
    QVERIFY(ed->pickEffect("Color Chase"));
    QComboBox *own = ed->findChild<QComboBox *>("edOwnColour");
    const int at = own->findText("Red");
    QVERIFY(at > 0);
    own->setCurrentIndex(at);
    emit own->activated(at);
    QCOMPARE(ed->ownLooks(), QList<quint32>({ red->id() }));
    const Scene *preview = qobject_cast<Scene *>(m_doc->function(ed->previewSceneId()));
    QCOMPARE(preview->palettes(), QList<quint32>({ ed->draftId(), red->id() }));   // scoped under it

    const quint32 pid = ed->keepOneOff();
    const QString key = effectKey(st->effectKind(m_doc->palette(pid)));
    QCOMPARE(st->cue(c1)->layer(l1)->look(key)->own, QList<quint32>({ red->id() }));
    QCOMPARE(layerScene(m_doc, c1)->palettes(), QList<quint32>({ pid, red->id() }));
}

/* Opened from the Show Tree the designer could have ~470 px whatever the
   window's width: the layers column's floor was read before the column was laid
   out and came out far too small, and a column already showing kept its old,
   wide share. */
void EffectDesigner_Test::theDesignerHasRoomInTheShowTree()
{
    FixtureGroup *towers = group("Towers", 0, 3);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    Target t;
    t.groups << towers->id();
    const quint32 l1 = st->addLayer(c1, t);
    EffectDesigner::plugIntoWorkbench();
    // The window as it opens: nothing resizes it afterwards.
    for (int wide : { 1024, 1440, 1620, 1700, 1860 })
    {
        ShowTreeView view(nullptr, m_doc);
        view.resize(wide, 780);
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        QVERIFY(view.designEffectOnLayer(c1, l1, t));
        Workbench *bench = view.dockedWorkbench();
        QVERIFY(bench != nullptr);
        EffectDesigner *ed = qobject_cast<EffectDesigner *>(bench->effectPane());
        QWidget *column = bench->findChild<QWidget *>("workbenchColumn");
        QVERIFY(ed != nullptr && column != nullptr);
        auto roomy = [&]() {
            return ed->width() >= Workbench::kDesignerWants
                   && (!column->isVisible() || column->width() <= qMax(Workbench::kLayersWant, column->minimumSizeHint().width()) + 1);
        };
        // From the first moment, and through everything that arrives after it
        // (what plays is named, the effects are listed): it never shrinks back.
        for (int i = 0; i < 25; ++i)
        {
            QApplication::processEvents();
            QVERIFY2(roomy(), qPrintable(QStringLiteral("window %1, look %2: the designer has %3 px of the "
                                                        "Workbench's %4, the layers column %5 (floor %6)")
                                             .arg(wide).arg(i).arg(ed->width()).arg(bench->width())
                                             .arg(column->isVisible() ? column->width() : 0)
                                             .arg(column->minimumSizeHint().width())));
            QTest::qWait(20);
        }
    }
}

void EffectDesigner_Test::theShowTreeOpensItOnALayer()
{
    /* Board Q263: both doors -- a layer's right-click Design Effect… and
       its Effect row's ⋯ -- open the designer in the DOCKED WORKBENCH's
       editor pane, on that layer's fixtures. No modal window, and what is
       kept lands on the layer. */
    FixtureGroup *towers = group("Towers", 0, 3);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    Target t;
    t.groups << towers->id();
    const quint32 l1 = st->addLayer(c1, t);
    EffectDesigner::plugIntoWorkbench();

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(l1, c1));

    // Drive the menus as a person would, never waiting on one.
    QStringList menuActions;
    QString wanted;
    bool triggered = false;
    QTimer driver;
    connect(&driver, &QTimer::timeout, this, [&]() {
        QMenu *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        if (menu == nullptr)
            return;
        if (menuActions.isEmpty())
            for (QAction *a : menu->findChildren<QAction *>())
                menuActions << a->objectName();
        QAction *a = wanted.isEmpty() ? nullptr : menu->findChild<QAction *>(wanted);
        if (a != nullptr && !triggered)
        {
            triggered = true;
            QTimer::singleShot(0, a, &QAction::trigger);
            return;
        }
        menu->close();
    });
    driver.start(20);

    // 1. The layer's right-click menu offers it, and it opens the pane.
    wanted = QStringLiteral("stDesignEffectLayer");
    QTreeWidgetItem *item = view.m_tree->currentItem();
    QVERIFY(item != nullptr);
    view.slotTreeContextMenu(view.m_tree->visualItemRect(item).center());
    QVERIFY2(menuActions.contains("stDesignEffectLayer"), qPrintable(menuActions.join(',')));
    QTRY_VERIFY(view.isWorkbenchDocked());
    Workbench *bench = view.dockedWorkbench();
    QVERIFY(bench != nullptr);
    EffectDesigner *ed = qobject_cast<EffectDesigner *>(bench->effectPane());
    QVERIFY2(ed != nullptr, "the layer's designer is not in the Workbench's pane");
    QVERIFY2(QApplication::activeModalWidget() == nullptr, "a modal window opened");
    QVERIFY(!ed->isBench());
    QCOMPARE(ed->targetGroups(), QList<quint32>({ towers->id() }));
    // In Context / Solo is shown, and it is the cue's one Solo.
    QVERIFY(!ed->findChild<QPushButton *>("edSolo")->isHidden());
    ed->setSolo(true);
    QVERIFY(bench->isSolo());
    ed->setSolo(false);
    QVERIFY(!bench->isSolo());
    // Nothing picked yet, so nothing to ask about: ↩ leaves at once.
    QVERIFY(!ed->hasUnkeptChanges());
    QVERIFY(bench->backOut());
    QVERIFY(bench->effectPane() == nullptr);

    // 2. The Effect row's ⋯ → Design a New Effect…: the same pane, and
    // Keep on This Layer puts the effect on the layer.
    menuActions.clear();
    triggered = false;
    wanted = QStringLiteral("stDesignEffect");
    view.attributeMenu(c1, l1, Target(), t, QStringLiteral("Effect."), view.mapToGlobal(QPoint(10, 10)));
    QVERIFY(triggered);
    driver.stop();
    QTRY_VERIFY(qobject_cast<EffectDesigner *>(view.dockedWorkbench()->effectPane()) != nullptr);
    ed = qobject_cast<EffectDesigner *>(view.dockedWorkbench()->effectPane());
    QCOMPARE(ed->targetGroups(), QList<quint32>({ towers->id() }));
    QVERIFY(ed->pickEffect("Dimmer Phaser"));
    QVERIFY(ed->keepOneOff() != QLCPalette::invalidId());
    const Layer *layer = st->cue(c1)->layer(l1);
    bool hasEffect = false;
    for (const Look &l : layer->looks)
        if (isEffectKey(l.key) && !l.palettes.isEmpty()
            && m_doc->palette(l.palettes.first())->scriptPath().endsWith("dimmer-phaser.js"))
            hasEffect = true;
    QVERIFY(hasEffect);
    // Kept: the pane stays open on it, with nothing left to ask about.
    QCOMPARE(view.dockedWorkbench()->effectPane(), static_cast<QWidget *>(ed));
    QVERIFY(!ed->hasUnkeptChanges());
    QVERIFY(st->previewedCue() == c1 || st->previewedCue() == invalidId());

    // ... and it shows what was kept, ready to change: it used to go blank,
    // every setting gone and its buttons greyed.
    QTRY_VERIFY(m_doc->palette(ed->draftId()) != nullptr);
    QVERIFY(m_doc->palette(ed->draftId())->scriptPath().endsWith("dimmer-phaser.js"));
    QVERIFY(!ed->hasUnkeptChanges());
    // Kept again, it is still the layer's one effect.
    QVERIFY(ed->pickEffect("Color Chase"));
    QVERIFY(ed->hasUnkeptChanges());
    QVERIFY(ed->keepOneOff() != QLCPalette::invalidId());
    QTRY_VERIFY(m_doc->palette(ed->draftId()) != nullptr);
    int effects = 0;
    for (const Look &l : st->cue(c1)->layer(l1)->looks)
        if (isEffectKey(l.key))
            for (quint32 pid : l.palettes)
            {
                ++effects;
                QVERIFY(m_doc->palette(pid)->scriptPath().endsWith("color-chase.js"));
            }
    QCOMPARE(effects, 1);
}

void EffectDesigner_Test::theAddEffectBarDesignsOnTheSelectedLayer()
{
    FixtureGroup *towers = group("Towers", 0, 3);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    Target t;
    t.groups << towers->id();
    const quint32 l1 = st->addLayer(c1, t);
    EffectDesigner::plugIntoWorkbench();

    ShowTreeView view(nullptr, m_doc);
    view.resize(1300, 820);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.openInWorkbench(c1, l1));
    Workbench *bench = view.dockedWorkbench();
    QVERIFY(bench != nullptr);

    // The tooltip names the layer, and the action does what it says.
    QAction *design = bench->findChild<QAction *>(QStringLiteral("workbenchDesignEffect"));
    QVERIFY(design != nullptr);
    QVERIFY2(design->toolTip().contains(QStringLiteral("selected layer")), qPrintable(design->toolTip()));
    design->trigger();
    EffectDesigner *ed = qobject_cast<EffectDesigner *>(bench->effectPane());
    QVERIFY2(ed != nullptr, "+ Effect > Effect Palette... opened no designer");
    QVERIFY2(!ed->isBench(), "it went to the bench instead of the layer");
    QCOMPARE(ed->targetGroups(), QList<quint32>({ towers->id() }));
    // The cue stays loaded behind it (before Q263 the bench unloaded it).
    TreeCueStack *cs = qobject_cast<TreeCueStack *>(bench->stack());
    QVERIFY(cs != nullptr);
    QCOMPARE(cs->cueId(), c1);

    // Kept: on that layer, beside the effects it has.
    QVERIFY(ed->pickEffect("Dimmer Phaser"));
    QVERIFY(ed->keepOneOff() != QLCPalette::invalidId());
    bool landed = false;
    for (const Look &l : st->cue(c1)->layer(l1)->looks)
        landed = landed || (isEffectKey(l.key) && !l.palettes.isEmpty());
    QVERIFY2(landed, "the effect did not land on the selected layer");
}

/* Board Q263: a draft nobody kept is not dropped in silence. Clicking
   another row, or ↩, asks; Keep designing puts the selection back and the
   designer is still there. */
void EffectDesigner_Test::leavingADesignerAsksFirst()
{
    FixtureGroup *towers = group("Towers", 0, 3);
    FixtureGroup *spots = group("Spots", 3, 2);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    Target t;
    t.groups << towers->id();
    const quint32 l1 = st->addLayer(c1, t);
    Target t2;
    t2.groups << spots->id();
    st->addLayer(c1, t2);
    EffectDesigner::plugIntoWorkbench();

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    const int palettes = m_doc->palettes().count();      // before the draft
    QVERIFY(view.designEffectOnLayer(c1, l1, t));
    Workbench *bench = view.dockedWorkbench();
    QVERIFY(bench != nullptr);
    EffectDesigner *ed = qobject_cast<EffectDesigner *>(bench->effectPane());
    QVERIFY(ed != nullptr);
    QVERIFY(ed->pickEffect("Dimmer Phaser"));
    QVERIFY(ed->hasUnkeptChanges());

    // Keep designing: the pane stays, and so does the selection.
    QString asked;
    bool leave = false;
    bench->setConfirm([&asked, &leave](const QString &, const QString &text) {
        asked = text;
        return leave;
    });
    const int designing = bench->rows()->layerOf(bench->rows()->currentItem());
    QTreeWidgetItem *other = bench->rows()->layerItem(designing == 0 ? 1 : 0);
    QVERIFY(other != nullptr);
    bench->rows()->setCurrentItem(other);
    QVERIFY2(asked.contains("hasn't been kept"), qPrintable(asked));
    QCOMPARE(bench->effectPane(), static_cast<QWidget *>(ed));
    QCOMPARE(bench->rows()->layerOf(bench->rows()->currentItem()), designing);

    // Leave: the pane goes, and the draft left nothing behind.
    leave = true;
    bench->rows()->setCurrentItem(other);
    QCOMPARE(bench->effectPane(), nullptr);
    QCOMPARE(m_doc->palettes().count(), palettes);
    QVERIFY(st->cue(c1)->layer(l1)->looks.isEmpty());
}

/* Record as a Cue while a draft is being designed: the cue is made, Keep
   designing keeps the Workbench and the selection where they are, and the
   hint says so instead of showing the new cue. */
void EffectDesigner_Test::recordAsACueKeepsDesigning()
{
    FixtureGroup *towers = group("Towers", 0, 3);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    Target t;
    t.groups << towers->id();
    const quint32 l1 = st->addLayer(c1, t);
    Scene *take = new Scene(m_doc);
    take->setName("Take");
    take->setValue(m_doc->fixtures().first()->id(), 0, 77);
    m_doc->addFunction(take);
    EffectDesigner::plugIntoWorkbench();

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.designEffectOnLayer(c1, l1, t));
    Workbench *bench = view.dockedWorkbench();
    QVERIFY(bench != nullptr);
    EffectDesigner *ed = qobject_cast<EffectDesigner *>(bench->effectPane());
    QVERIFY(ed != nullptr);
    QVERIFY(ed->pickEffect("Dimmer Phaser"));
    int asked = 0;
    bench->setConfirm([&asked](const QString &, const QString &) { ++asked; return false; });

    const quint32 made = view.recordAsCue(take->id());
    QVERIFY(st->cue(made) != nullptr);
    QCOMPARE(asked, 1);
    QCOMPARE(bench->effectPane(), static_cast<QWidget *>(ed));
    QCOMPARE(view.currentCueId(), c1);
    const QLabel *hint = view.findChild<QLabel *>("stDropHint");
    QVERIFY(hint != nullptr);
    QVERIFY2(hint->text().contains("Still on"), qPrintable(hint->text()));
}

/* Board Q264: in the qlcconsole view the Library's effect doors open the
   designer -- + Palette ▸ Effect on the bench (nothing is made until it is
   kept) and Edit Effect on the palette it starts from -- while every other
   palette type stays the Look Editor's. */
void EffectDesigner_Test::theLibrarysEffectDoorsOpenTheDesigner()
{
    FixtureGroup *towers = group("Towers", 0, 3);
    QLCPalette *chase = effectPalette(m_doc, "Chase", "Color Chase");
    QLCPalette *blue = new QLCPalette(QLCPalette::Color, m_doc);
    blue->setName("Blue");
    blue->setValue(QLCPalette::colorToString(Qt::blue, QColor(Qt::black)));
    QVERIFY(m_doc->addPalette(blue));
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    Target t;
    t.groups << towers->id();
    st->addLayer(c1, t);
    EffectDesigner::plugIntoWorkbench();

    ShowTreeView view(nullptr, m_doc);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(c1));

    // + Palette ▸ Effect: the bench, on the cue's own groups, and nothing
    // in the show until it is kept (the draft is a one-off of the tree's,
    // in no list).
    auto namedEffects = [this]() {
        int n = 0;
        for (const QLCPalette *p : m_doc->palettes())
            if (p->type() == QLCPalette::Effect && !m_doc->showTree()->isInlinePalette(p->id()))
                ++n;
        return n;
    };
    const int named = namedEffects();
    // The Library's own menu item, as a person clicks it.
    QAction *make = view.findChild<QAction *>(QStringLiteral("stNewPaletteEffect"));
    if (make == nullptr)
        if (QToolButton *plus = view.findChild<QToolButton *>(QStringLiteral("stNewPalette")))
            if (plus->menu() != nullptr)
            {
                emit plus->menu()->aboutToShow();
                QApplication::processEvents();
                for (QAction *a : plus->menu()->actions())
                    if (a->objectName() == QLatin1String("stNewPaletteEffect"))
                        make = a;
            }
    QVERIFY2(make != nullptr, "no + Palette > Effect in the Library");
    make->trigger();
    QVERIFY(view.isWorkbenchDocked());
    Workbench *bench = view.dockedWorkbench();
    QVERIFY(bench != nullptr);
    EffectDesigner *ed = qobject_cast<EffectDesigner *>(bench->effectPane());
    QVERIFY2(ed != nullptr, "+ Palette > Effect did not open the designer");
    QVERIFY(ed->isBench());
    QCOMPARE(ed->tryOnGroups(), QList<quint32>({ towers->id() }));
    QCOMPARE(namedEffects(), named);
    // The cue it was opened from stays loaded, so Make a Layer can put it there.
    QCOMPARE(ed->cameFromCue(), c1);
    ed->cancel();

    // Edit Effect in the Library's palette menu (the canon's own hook):
    // the designer, started from that palette.
    ContextMenus::PalettePlace place = view.paletteMenuPlace();
    QVERIFY(place.edit != nullptr);
    place.edit(chase->id());
    ed = qobject_cast<EffectDesigner *>(view.dockedWorkbench()->effectPane());
    QVERIFY2(ed != nullptr, "Edit Effect did not open the designer");
    QCOMPARE(ed->originalId(), chase->id());
    ed->cancel();

    // Edit Palette on every other type: the Look Editor, not the designer.
    place.edit(blue->id());
    Workbench *docked = view.dockedWorkbench();
    QCOMPARE(docked->currentPage(), Workbench::LookPage);
    QCOMPARE(docked->currentPaletteId(), blue->id());
    QVERIFY2(qobject_cast<EffectDesigner *>(docked->effectPane()) == nullptr,
             "the designer was left in the pane under the Look Editor");
}

/* The headline of board Q263 is a pane in the Workbench, so it has to fit
   the window the product calls its smallest (1024x640). The designer's
   rows of controls scroll sideways (ShrinkableBar) instead of holding the
   window open, and no combo is cut mid-word. */
void EffectDesigner_Test::theDesignerFitsTheSmallestWindow()
{
    FixtureGroup *towers = group("Towers", 0, 3);
    QLCPalette *chase = effectPalette(m_doc, "Chase", "Color Chase");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("Dance"), "01-Opening", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "Dance Break");
    Target t;
    t.groups << towers->id();
    const quint32 l1 = st->addLayer(c1, t);
    st->setLayerLook(c1, l1, st->lookForPalette(chase->id()));
    EffectDesigner::plugIntoWorkbench();

    ShowTreeView view(nullptr, m_doc);
    view.resize(1024, 640);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTest::qWait(100);
    // The page's own floor at that size, with no designer in the pane.
    QVERIFY(view.openInWorkbench(c1, l1));
    QTest::qWait(150);
    const QSize plain = view.size();

    auto fits = [&view, plain](const char *what) {
        QTest::qWait(250);
        if (view.width() <= plain.width() && view.height() <= plain.height())
            return;
        // Say which children are holding it open, widest first.
        QList<QPair<int, QString>> wide;
        if (Workbench *b = view.dockedWorkbench())
            if (QWidget *pane = b->effectPane())
                for (QWidget *w : pane->findChildren<QWidget *>())
                    if (w->isVisibleTo(pane) && w->minimumSizeHint().width() > 150)
                        wide << qMakePair(w->minimumSizeHint().width(),
                                          QStringLiteral("%1(%2)").arg(QString::fromLatin1(w->metaObject()->className()),
                                                                       w->objectName()));
        std::sort(wide.begin(), wide.end(), [](const QPair<int, QString> &a, const QPair<int, QString> &b) {
            return a.first > b.first;
        });
        QStringList said;
        for (int i = 0; i < wide.size() && i < 8; ++i)
            said << QStringLiteral("%1 %2").arg(wide.at(i).second).arg(wide.at(i).first);
        QFAIL(qPrintable(QStringLiteral("%1: the window grew to %2x%3 (the page alone needs %4x%5); "
                                        "widest in the pane: %6")
                             .arg(QString::fromLatin1(what)).arg(view.width()).arg(view.height())
                             .arg(plain.width()).arg(plain.height())
                             .arg(said.isEmpty() ? QStringLiteral("(nothing over 150px)")
                                                 : said.join(QStringLiteral(", ")))));
    };

    // 1. The layer's Effect row (board Q263).
    TreeCueStack *cs = qobject_cast<TreeCueStack *>(view.dockedWorkbench()->stack());
    QVERIFY(cs != nullptr);
    const int li = cs->indexOfLayer(l1);
    QVERIFY(li >= 0);
    int ai = -1;
    for (int i = 0; i < cs->layers().at(li).attributes.size(); ++i)
        if (cs->layers().at(li).attributes.at(i).key.startsWith(QLatin1String("Effect.")))
            ai = i;
    QVERIFY(ai >= 0);
    ProgrammingOutline::Row r;
    r.kind = ProgrammingOutline::AttributeRow;
    r.id = quint32(ai);
    r.scene = quint32(li);
    QVERIFY(view.dockedWorkbench()->selectRow(r));
    EffectDesigner *ed = qobject_cast<EffectDesigner *>(view.dockedWorkbench()->effectPane());
    QVERIFY(ed != nullptr);
    fits("a layer's effect");

    /* Nothing in it is cut mid-word (UX-36): each combo's text fits the
       field the style gives it, at this smallest size. */
    for (const char *name : { "edOwnColour", "edOwnDimmer", "effectSpeedMaster" })
    {
        QComboBox *c = nullptr;
        for (QComboBox *box : ed->findChildren<QComboBox *>(QLatin1String(name)))
            if (box->isVisibleTo(ed))
                c = box;
        if (c == nullptr)
            continue;           // the Speed row belongs to the effect picked
        QStyleOptionComboBox opt;
        opt.initFrom(c);
        opt.frame = c->hasFrame();
        const QRect field = c->style()->subControlRect(QStyle::CC_ComboBox, &opt,
                                                       QStyle::SC_ComboBoxEditField, c);
        const int need = c->fontMetrics().horizontalAdvance(c->currentText());
        QVERIFY2(field.width() >= need,
                 qPrintable(QStringLiteral("%1 shows \"%2\" in %3px, it needs %4px at %5x%6")
                                .arg(QString::fromLatin1(name), c->currentText())
                                .arg(field.width()).arg(need).arg(view.width()).arg(view.height())));
    }

    // 2. The bench, from the Library (board Q264).
    ed->cancel();
    QVERIFY(view.designEffectPalette(QLCPalette::invalidId()));
    QVERIFY(qobject_cast<EffectDesigner *>(view.dockedWorkbench()->effectPane()) != nullptr);
    fits("the bench");
}

/* Why the designer grew the window 6-24 px now and then, under load: a
   row of controls (ShrinkableBar) counted its scroll bar in its MINIMUM
   height whenever it was narrower than its row. The Workbench puts the
   designer into a page that is not showing yet, so the rows' first layout
   is at a stale, narrow width; if that minimum reached the window before
   the rows had their real width (where they fit), the window grew to it
   and never shrank back. The scroll bar belongs in the preferred height
   only: a minimum must not depend on the bar's own width of the moment. */
void EffectDesigner_Test::aScrollingRowNeverGrowsTheWindow()
{
    QWidget win;
    QVBoxLayout *v = new QVBoxLayout(&win);
    QWidget *row = new QWidget;
    QHBoxLayout *h = new QHBoxLayout(row);
    h->setContentsMargins(0, 0, 0, 0);
    for (int i = 0; i < 4; ++i)
        h->addWidget(new QPushButton(QStringLiteral("Button %1").arg(i + 1), row));
    ShrinkableBar *bar = new ShrinkableBar(row, &win);
    v->addWidget(bar);
    v->addStretch(1);
    win.resize(640, 300);
    win.show();
    QVERIFY(QTest::qWaitForWindowExposed(&win));
    QTest::qWait(50);
    const int rowH = row->sizeHint().height();
    const int sbH = bar->horizontalScrollBar()->sizeHint().height();
    QCOMPARE(bar->horizontalScrollBar()->maximum(), 0);
    QCOMPARE(bar->height(), rowH);

    // Narrower than its row (as on a stale first pass): it scrolls, and asks
    // for the scroll bar's room -- but its minimum stays the row's height.
    const int narrow = row->minimumSizeHint().width() / 2;
    win.resize(narrow + 2 * v->contentsMargins().left(), 300);
    QTest::qWait(100);
    QVERIFY2(bar->width() < row->minimumSizeHint().width(), qPrintable(QString::number(bar->width())));
    QCOMPARE(bar->minimumSizeHint().height(), rowH);
    QCOMPARE(bar->sizeHint().height(), rowH + sbH);
    // With the room there, the layout gives it the scroll bar's height too.
    QTRY_COMPARE(bar->height(), rowH + sbH);
}

/* UX-34 / UX-36: the designer pane's width is what the Workbench gives it,
   and the controls the review named must lie WHOLLY inside what the person
   sees -- mapped through every parent (the scrolling rows' viewports clip
   them), not just isVisible(). */
static bool whollyShown(const QWidget *w, QString *why)
{
    if (w == nullptr || !w->isVisibleTo(w->window()))
    {
        *why = QStringLiteral("not shown");
        return false;
    }
    QRect r = w->rect();
    for (const QWidget *p = w->parentWidget(); p != nullptr; p = p->parentWidget())
    {
        r = QRect(w->mapTo(p, QPoint(0, 0)), w->size());
        if (!p->rect().contains(r))
        {
            *why = QStringLiteral("cut by %1(%2): %3,%4 %5x%6 in %7x%8")
                       .arg(QString::fromLatin1(p->metaObject()->className()), p->objectName())
                       .arg(r.x()).arg(r.y()).arg(r.width()).arg(r.height())
                       .arg(p->width()).arg(p->height());
            return false;
        }
    }
    return true;
}

void EffectDesigner_Test::theDesignerControlsAreWhollyVisible_data()
{
    QTest::addColumn<int>("w");
    QTest::addColumn<int>("h");
    QTest::newRow("1024x640") << 1024 << 640;
    QTest::newRow("1440x900") << 1440 << 900;
    QTest::newRow("1920x1080") << 1920 << 1080;
}

void EffectDesigner_Test::theDesignerControlsAreWhollyVisible()
{
    QFETCH(int, w);
    QFETCH(int, h);
    FixtureGroup *towers = group("Towers", 0, 3);
    QLCPalette *chase = effectPalette(m_doc, "Chase", "Color Chase");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("Dance"), "01-Opening", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "Dance Break");
    Target t;
    t.groups << towers->id();
    const quint32 l1 = st->addLayer(c1, t);
    st->setLayerLook(c1, l1, st->lookForPalette(chase->id()));
    EffectDesigner::plugIntoWorkbench();

    ShowTreeView view(nullptr, m_doc);
    view.resize(w, h);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QTest::qWait(100);
    QVERIFY(view.openInWorkbench(c1, l1));
    QTest::qWait(150);
    TreeCueStack *cs = qobject_cast<TreeCueStack *>(view.dockedWorkbench()->stack());
    QVERIFY(cs != nullptr);
    const int li = cs->indexOfLayer(l1);
    int ai = -1;
    for (int i = 0; i < cs->layers().at(li).attributes.size(); ++i)
        if (cs->layers().at(li).attributes.at(i).key.startsWith(QLatin1String("Effect.")))
            ai = i;
    QVERIFY(ai >= 0);
    ProgrammingOutline::Row r;
    r.kind = ProgrammingOutline::AttributeRow;
    r.id = quint32(ai);
    r.scene = quint32(li);
    QVERIFY(view.dockedWorkbench()->selectRow(r));
    EffectDesigner *ed = qobject_cast<EffectDesigner *>(view.dockedWorkbench()->effectPane());
    QVERIFY(ed != nullptr);
    QTest::qWait(400);
    /* Show All Effects appears once the browser knows the fixtures to fit (a
       patched group; this rig's stand-in fixtures may not say). Tell it, so
       the control is on screen to be measured. */
    EffectBrowser *browser = ed->findChild<EffectBrowser *>(QStringLiteral("edBrowser"));
    QVERIFY(browser != nullptr);
    if (!browser->showAllButton()->isVisibleTo(ed))
    {
        browser->setTargets(EffectFit::targetsOf(m_doc, towers->fixtureList()));
        QTest::qWait(150);
    }

    QStringList bad;
    auto check = [&bad](const QWidget *c, const QString &name) {
        QString why;
        if (!whollyShown(c, &why))
            bad << QStringLiteral("%1: %2").arg(name, why);
    };
    int named = 0;
    for (const char *n : { "edSolo", "edInContext", "edOwnColour", "edOwnDimmer", "effectShowAll" })
    {
        // The designer's own browser (the Look Editor keeps a hidden picker of its own).
        QWidget *c = QLatin1String(n) == QLatin1String("effectShowAll")
                         ? static_cast<QWidget *>(ed->findChild<EffectBrowser *>(QStringLiteral("edBrowser"))->showAllButton())
                         : ed->findChild<QWidget *>(QLatin1String(n));
        QVERIFY2(c != nullptr, n);
        if (QLatin1String(n) == QLatin1String("effectShowAll") && !c->isVisibleTo(ed))
        {
            QStringList chain;
            for (const QWidget *p = c; p != nullptr && p != ed; p = p->parentWidget())
                chain << QStringLiteral("%1(%2)%3").arg(QString::fromLatin1(p->metaObject()->className()),
                                                       p->objectName(), p->isHidden() ? QStringLiteral("H") : QString());
            QFAIL(qPrintable(QStringLiteral("Show All Effects is not shown on a layer with fixtures: ") + chain.join(QStringLiteral(" < "))));
        }
        check(c, QLatin1String(n));
        ++named;
    }
    // The second colour's toggle only once there is a first.
    // Every parameter's value box (a number beside its slider).
    const QList<QDoubleSpinBox *> boxes = ed->findChildren<QDoubleSpinBox *>(QRegularExpression(QStringLiteral("^effectParam_")));
    QVERIFY2(!boxes.isEmpty(), "the effect shows no parameter value boxes");
    auto checkBoxes = [&](const QString &when) {
        for (QDoubleSpinBox *b : boxes)
            if (b->isVisibleTo(ed))
            {
                // Horizontal containment: a long list may scroll down, never sideways.
                bool ok = true;
                for (const QWidget *p = b->parentWidget(); p != nullptr && ok; p = p->parentWidget())
                {
                    const QRect m(b->mapTo(p, QPoint(0, 0)), b->size());
                    if (m.left() < 0 || m.right() >= p->width())
                    {
                        bad << QStringLiteral("%1%2: cut sideways by %3(%4), x %5..%6 of %7")
                                   .arg(b->objectName(), when, QString::fromLatin1(p->metaObject()->className()),
                                        p->objectName()).arg(m.left()).arg(m.right()).arg(p->width());
                        ok = false;
                    }
                }
            }
    };
    checkBoxes(QString());
    /* The settings side dragged as narrow as the splitter lets it: still
       whole (the settings column asks for its rows' width, plus its scroll
       bar; any font, any platform). */
    QSplitter *edSplit = ed->findChild<QSplitter *>(QStringLiteral("edSplit"));
    QVERIFY(edSplit != nullptr);
    const QList<int> before = edSplit->sizes();
    edSplit->setSizes({ before.value(0) + before.value(1), 0 });
    QTest::qWait(150);
    checkBoxes(QStringLiteral(" (settings side at its narrowest)"));
    edSplit->setSizes(before);
    QVERIFY(named == 5);
    if (!bad.isEmpty())
    {
        // Where the width went: each visible splitter's panes.
        for (QSplitter *sp : view.findChildren<QSplitter *>())
            if (sp->isVisible())
            {
                QStringList z;
                for (int i = 0; i < sp->count(); ++i)
                    z << QStringLiteral("%1(min %2)").arg(sp->sizes().at(i)).arg(sp->widget(i)->minimumSizeHint().width());
                bad << QStringLiteral("split %1 [%2]").arg(sp->objectName(), z.join(QLatin1Char(' ')));
            }
        bad << QStringLiteral("designer %1 wide").arg(ed->width());
    }
    QVERIFY2(bad.isEmpty(), qPrintable(QStringLiteral("at %1x%2:\n").arg(w).arg(h) + bad.join(QLatin1Char('\n'))));
}

namespace
{
/* What QMacStyle::polish() does to a document-mode tab bar, whatever the
   palette (Qt 6.8 to 6.10): #111111 words. And the bar it draws under them
   with macOS in Dark. The style itself needs the cocoa platform. */
class MacTabStyle final : public QProxyStyle
{
public:
    MacTabStyle() : QProxyStyle(QStyleFactory::create(QStringLiteral("Fusion"))) { }
    using QProxyStyle::polish;

    void polish(QWidget *w) override
    {
        QProxyStyle::polish(w);
        QTabBar *bar = qobject_cast<QTabBar *>(w);
        if (bar == nullptr || !bar->documentMode())
            return;
        QPalette p = w->palette();
        p.setColor(QPalette::WindowText, QColor(17, 17, 17));
        w->setPalette(p);
        w->setAttribute(Qt::WA_SetPalette, false);
    }

    void drawPrimitive(PrimitiveElement e, const QStyleOption *o, QPainter *p, const QWidget *w) const override
    {
        const QTabBar *bar = qobject_cast<const QTabBar *>(w);
        if (e == PE_FrameTabBarBase && bar != nullptr && bar->documentMode())
            p->fillRect(w->rect(), QColor(38, 38, 38));
        else
            QProxyStyle::drawPrimitive(e, o, p, w);
    }
};

double lum(const QColor &c)
{
    auto lin = [](qreal v) { return v <= 0.03928 ? v / 12.92 : qPow((v + 0.055) / 1.055, 2.4); };
    return 0.2126 * lin(c.redF()) + 0.7152 * lin(c.greenF()) + 0.0722 * lin(c.blueF());
}

double contrastOf(const QColor &a, const QColor &b)
{
    return (qMax(lum(a), lum(b)) + 0.05) / (qMin(lum(a), lum(b)) + 0.05);
}

/* The words in @p area of @p w as drawn: the commonest colour is the page,
   the one furthest from it the ink. */
double drawnContrast(QWidget *w, const QRect &area)
{
    const QImage img = w->grab(area).toImage().convertToFormat(QImage::Format_RGB32);
    QHash<QRgb, int> count;
    for (int y = 0; y < img.height(); ++y)
        for (int x = 0; x < img.width(); ++x)
            ++count[img.pixel(x, y)];
    QRgb page = 0;
    int most = 0;
    for (auto it = count.constBegin(); it != count.constEnd(); ++it)
        if (it.value() > most)
        {
            most = it.value();
            page = it.key();
        }
    double best = 1.0;
    for (auto it = count.constBegin(); it != count.constEnd(); ++it)
        best = qMax(best, contrastOf(QColor(it.key()), QColor(page)));
    return best;
}

/* The designer where the app has it: in a page of the main tabs, under the
   app's chrome style sheet. */
struct ThemedDesigner
{
    explicit ThemedDesigner(Doc *doc)
        : nativePalette(QApplication::palette()), nativeStyle(QApplication::style()->name())
    {
        QApplication::setStyle(new MacTabStyle);
        window.resize(1100, 860);
        QVBoxLayout *v = new QVBoxLayout(&window);
        QTabWidget *main = new QTabWidget(&window);
        main->setObjectName(QStringLiteral("MainTabs"));
        v->addWidget(main);
        ed = new EffectDesigner(doc);
        main->addTab(ed, QStringLiteral("Show Tree"));
        main->addTab(new QWidget, QStringLiteral("Run"));
    }
    ~ThemedDesigner()
    {
        QApplication::setStyle(nativeStyle);
        QApplication::setPalette(nativePalette);
    }
    void setTheme(int theme)
    {
        QPalette pal = App::themePalette(theme, nativePalette);
        // As macOS has it (its own themes never set Mid): #242424 in Dark.
        pal.setColor(QPalette::Mid, lum(pal.color(QPalette::Window)) < 0.18 ? QColor(36, 36, 36)
                                                                            : QColor("#b8b8b8"));
        QApplication::setPalette(pal);
        window.setStyleSheet(AppUtil::getStyleSheet(QStringLiteral("MAIN")));
        QTest::qWait(30);
    }
    QPalette nativePalette;
    QString nativeStyle;
    QWidget window;
    EffectDesigner *ed = nullptr;
};
}

void EffectDesigner_Test::itsWordsReadOnEveryTheme()
{
    FixtureGroup *towers = group("Towers", 0, 4);
    QLCPalette *phaser = effectPalette(m_doc, "Strobe", "Dimmer Phaser");
    ThemedDesigner t(m_doc);
    t.ed->setTryOnGroups({ towers->id() });
    t.ed->setEffect(phaser->id());
    t.window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&t.window));
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");

    QStringList faint;
    int measured = 0;
    for (const QPair<int, QString> &theme : App::themeChoices())
    {
        t.setTheme(theme.first);        // the designer stays open
        for (const char *name : { "edOnRig", "edHint", "effectBasedOn" })
        {
            QLabel *l = t.ed->findChild<QLabel *>(QLatin1String(name));
            QVERIFY2(l != nullptr, name);
            const QString said = l->text();
            const bool hidden = l->isHidden();
            l->setText(QStringLiteral("MMMM ") + QString(3, QChar(0x2588)));
            l->show();
            QTest::qWait(5);
            const double c = drawnContrast(l, l->rect());
            if (c < 4.5)
                faint << QStringLiteral("%1 on %2: %3").arg(QLatin1String(name), theme.second).arg(c, 0, 'f', 2);
            ++measured;
            l->setText(said);
            l->setVisible(!hidden);
        }
        // "on the bench", in the title: a colour in its text.
        QLabel *title = t.ed->findChild<QLabel *>(QStringLiteral("edTitle"));
        QVERIFY(title != nullptr);
        QVERIFY2(title->text().contains(AppUtil::quietTextColor(QApplication::palette()).name()),
                 qPrintable(theme.second + QLatin1Char(' ') + title->text()));
        QTabWidget *tabs = t.ed->findChild<QTabWidget *>(QStringLiteral("effectTabs"));
        QVERIFY(tabs != nullptr);
        for (int i = 0; i < tabs->count(); ++i)
        {
            const double c = drawnContrast(tabs->tabBar(), tabs->tabBar()->tabRect(i).adjusted(8, 5, -8, -3));
            if (c < 4.5)
                faint << QStringLiteral("tab %1 on %2: %3").arg(tabs->tabText(i), theme.second).arg(c, 0, 'f', 2);
            ++measured;
        }
        if (!dir.isEmpty())
        {
            QDir().mkpath(dir);
            QVERIFY(t.window.grab().save(QDir(dir).filePath(QStringLiteral("designer-theme%1.png").arg(theme.first))));
        }
    }
    QCOMPARE(measured, 6 * 5);
    QVERIFY2(faint.isEmpty(), qPrintable(faint.join(QLatin1Char('\n'))));
}

void EffectDesigner_Test::noWordsInAGroovesColour()
{
    const QDir src(QStringLiteral(QLC_TEST_RESOURCE_ROOT) + QStringLiteral("../ui/src"));
    QVERIFY2(src.exists(), qPrintable(src.absolutePath()));
    // "color: palette(mid)", not "border-color:" or "background-color:".
    static const QRegularExpression words(QStringLiteral("(?<![-\\w])color:\\s*palette\\((mid|midlight)\\)"));
    QStringList found;
    int read = 0;
    QDirIterator it(src.absolutePath(), { QStringLiteral("*.cpp"), QStringLiteral("*.h") }, QDir::Files,
                    QDirIterator::Subdirectories);
    while (it.hasNext())
    {
        QFile f(it.next());
        QVERIFY(f.open(QIODevice::ReadOnly));
        ++read;
        if (words.match(QString::fromUtf8(f.readAll())).hasMatch())
            found << src.relativeFilePath(f.fileName());
    }
    QVERIFY(read > 100);
    QVERIFY2(found.isEmpty(), qPrintable(found.join(QStringLiteral(", "))
                                         + QStringLiteral(": use AppUtil::setThemedText()")));
}

void EffectDesigner_Test::timingLooksLikeASecondTab()
{
    FixtureGroup *towers = group("Towers", 0, 4);
    QLCPalette *phaser = effectPalette(m_doc, "Strobe", "Dimmer Phaser");
    ThemedDesigner t(m_doc);
    t.ed->setTryOnGroups({ towers->id() });
    t.ed->setEffect(phaser->id());
    t.window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&t.window));
    for (const QPair<int, QString> &theme : App::themeChoices())
    {
        t.setTheme(theme.first);
        QTabWidget *tabs = t.ed->findChild<QTabWidget *>(QStringLiteral("effectTabs"));
        QVERIFY(tabs != nullptr);
        QCOMPARE(tabs->tabText(1), QString("Timing"));
        QCOMPARE(tabs->currentIndex(), 0);
        // An edge down the left and right of the tab not picked.
        const QImage img = tabs->tabBar()->grab().toImage().convertToFormat(QImage::Format_RGB32);
        const qreal dpr = img.width() / qreal(tabs->tabBar()->width());
        const QRect r = tabs->tabBar()->tabRect(1);
        const QColor page = QApplication::palette().color(QPalette::Window);
        for (const bool left : { true, false })
        {
            double best = 1.0;
            for (int dx = 0; dx < 7; ++dx)
            {
                const int x = left ? r.left() + dx : r.right() - dx;
                best = qMax(best, contrastOf(img.pixelColor(int(x * dpr), int(r.center().y() * dpr)), page));
            }
            QVERIFY2(best >= 1.8, qPrintable(QStringLiteral("%1 edge on %2: %3")
                                             .arg(left ? "left" : "right", theme.second).arg(best)));
        }
    }
}

/* How far the middle of @p bar's tabs is from the middle of @p page, in px. */
static int offCentre(QTabBar *bar, QWidget *page)
{
    QRect tabs;
    for (int i = 0; i < bar->count(); ++i)
        tabs = tabs.united(bar->tabRect(i));
    return qAbs(bar->mapToGlobal(tabs.center()).x() - page->mapToGlobal(page->rect().center()).x());
}

void EffectDesigner_Test::tabStripsAreCentred()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    auto shot = [&dir](QWidget *w, const char *name) {
        return dir.isEmpty() || (QDir().mkpath(dir) && w->grab().save(QDir(dir).filePath(QLatin1String(name))));
    };
    FixtureGroup *towers = group("Towers", 0, 4);
    QLCPalette *phaser = effectPalette(m_doc, "Strobe", "Dimmer Phaser");
    ThemedDesigner t(m_doc);
    QApplication::setStyle(QStringLiteral("Fusion"));
    AppUtil::installAppStyle();         // the app's own
    t.setTheme(App::ThemeBlue);

    // The designer: its effect categories, and Shape | Timing.
    t.ed->setTryOnGroups({ towers->id() });
    t.ed->setEffect(phaser->id());
    t.window.resize(1500, 860);
    t.window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&t.window));
    QTest::qWait(50);
    QTabWidget *shape = t.ed->findChild<QTabWidget *>(QStringLiteral("effectTabs"));
    QVERIFY(shape != nullptr);
    QVERIFY2(offCentre(shape->tabBar(), shape) <= 3, qPrintable(QString::number(offCentre(shape->tabBar(), shape))));
    EffectBrowser *browser = t.ed->findChild<EffectBrowser *>();
    QVERIFY(browser != nullptr);
    QTabBar *cats = nullptr;
    for (QTabBar *b : browser->findChildren<QTabBar *>())
        cats = b;
    QVERIFY(cats != nullptr);
    // Centred is for tabs that fit; they scroll when they don't (below). How
    // much room they want is the font's, so the window grows until they fit.
    for (int w = 1600; cats->sizeHint().width() >= browser->width() && w <= 2600; w += 100)
    {
        t.window.resize(w, 860);
        QTest::qWait(50);
    }
    QStringList named;
    for (int i = 0; i < cats->count(); ++i)
        named << QStringLiteral("%1 %2").arg(cats->tabText(i)).arg(cats->tabRect(i).width());
    QVERIFY2(cats->sizeHint().width() < browser->width(),
             qPrintable(QStringLiteral("the tabs want %1 of the panel's %2 (%3)").arg(cats->sizeHint().width())
                        .arg(browser->width()).arg(named.join(QStringLiteral(", ")))));
    QVERIFY2(offCentre(cats, browser) <= 3, qPrintable(QString::number(offCentre(cats, browser))));
    QVERIFY(shot(&t.window, "centred-designer.png"));

    // More categories than fit: the whole width, and it scrolls.
    for (int i = 0; i < 14; ++i)
        cats->addTab(QStringLiteral("Category %1").arg(i));
    QTest::qWait(50);
    QVERIFY(cats->sizeHint().width() > browser->width());
    QVERIFY(cats->width() <= browser->width());
    QVERIFY(cats->width() > browser->width() - 30);
    QVERIFY(shot(&t.window, "too-many-tabs.png"));
    t.window.hide();

    // The Show Tree's cue page.
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("Dance"), "01-Opening", ListMode::Tracking);
    const quint32 cue = st->addCue(list, -1, "Dance Break");
    ShowTreeView view(nullptr, m_doc);
    view.setStyleSheet(AppUtil::getStyleSheet(QStringLiteral("MAIN")));
    view.resize(1440, 900);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(cue));
    QTest::qWait(100);
    QTabBar *cueTabs = view.findChild<QTabBar *>(QStringLiteral("stCueTabs"));
    QVERIFY(cueTabs != nullptr);
    QVERIFY(cueTabs->isVisible());
    QVERIFY(shot(&view, "centred-cue-page.png"));
    QVERIFY2(offCentre(cueTabs, cueTabs->parentWidget()) <= 12,
             qPrintable(QString::number(offCentre(cueTabs, cueTabs->parentWidget()))));
    view.hide();

    // Connections' Control Surfaces window.
    ControlSurfacesWindow surfaces(m_doc);
    surfaces.resize(1000, 640);
    surfaces.show();
    QVERIFY(QTest::qWaitForWindowExposed(&surfaces));
    QTest::qWait(50);
    QTabWidget *boards = surfaces.findChild<QTabWidget *>(QStringLiteral("controlSurfacesTabs"));
    QVERIFY(boards != nullptr);
    QVERIFY(shot(&surfaces, "centred-control-surfaces.png"));
    QVERIFY2(offCentre(boards->tabBar(), boards) <= 3, qPrintable(QString::number(offCentre(boards->tabBar(), boards))));
}

void EffectDesigner_Test::designerShots()
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (dir.isEmpty())
        QSKIP("QLC_SHOT_DIR not set");
    QDir().mkpath(dir);
    FixtureGroup *towers = group("Towers", 0, 3);
    QLCPalette *blue = new QLCPalette(QLCPalette::Color, m_doc);
    blue->setName("Blue");
    blue->setValue(QLCPalette::colorToString(Qt::blue, QColor(Qt::black)));
    QVERIFY(m_doc->addPalette(blue));
    QLCPalette *chase = effectPalette(m_doc, "Chase", "Color Chase");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("Dance"), "01-Opening", ListMode::Tracking);
    const quint32 c1 = st->addCue(list, -1, "Dance Break");
    Target t;
    t.groups << towers->id();
    const quint32 l1 = st->addLayer(c1, t);
    st->setLayerLook(c1, l1, st->lookForPalette(blue->id()));
    st->setLayerLook(c1, l1, st->lookForPalette(chase->id()));
    EffectDesigner::plugIntoWorkbench();

    for (const QSize &size : { QSize(1024, 640), QSize(1440, 900), QSize(1920, 1080) })
    {
        const QString tag = QStringLiteral("%1x%2").arg(size.width()).arg(size.height());
        ShowTreeView view(nullptr, m_doc);
        view.resize(size);
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        QVERIFY(view.selectNode(l1, c1));
        QTest::qWait(100);

        // 1. The cue's layer in the docked Workbench (unchanged by this work).
        QVERIFY(view.openInWorkbench(c1, l1));
        Workbench *bench = view.dockedWorkbench();
        QVERIFY(bench != nullptr);
        bench->rows()->expandAll();
        QTest::qWait(200);
        QVERIFY(view.grab().save(QDir(dir).filePath(QStringLiteral("docked-layer-%1.png").arg(tag))));

        // 2. Its Effect row: the designer (the Look Editor before Q263).
        TreeCueStack *cs = qobject_cast<TreeCueStack *>(bench->stack());
        QVERIFY(cs != nullptr);
        const int li = cs->indexOfLayer(l1);
        QVERIFY(li >= 0);
        int ai = -1;
        for (int i = 0; i < cs->layers().at(li).attributes.size(); ++i)
            if (cs->layers().at(li).attributes.at(i).key.startsWith(QLatin1String("Effect.")))
                ai = i;
        QVERIFY2(ai >= 0, "the layer has no Effect row");
        ProgrammingOutline::Row r;
        r.kind = ProgrammingOutline::AttributeRow;
        r.id = quint32(ai);
        r.scene = quint32(li);
        QVERIFY(bench->selectRow(r));
        QTest::qWait(400);
        QVERIFY(view.grab().save(QDir(dir).filePath(QStringLiteral("docked-effect-row-%1.png").arg(tag))));

        // 3. The Library's + Palette ▸ Effect (board Q264): the designer on
        // the bench here, an empty palette in the Look Editor before.
        QAction *make = view.findChild<QAction *>(QStringLiteral("stNewPaletteEffect"));
        if (make == nullptr)
            if (QToolButton *plus = view.findChild<QToolButton *>(QStringLiteral("stNewPalette")))
                if (plus->menu() != nullptr)
                {
                    emit plus->menu()->aboutToShow();
                    QTest::qWait(100);
                    for (QAction *a : plus->menu()->actions())
                        if (a->objectName() == QLatin1String("stNewPaletteEffect"))
                            make = a;
                }
        if (make != nullptr)
        {
            make->trigger();
            QTest::qWait(500);
            QVERIFY(view.grab().save(QDir(dir).filePath(QStringLiteral("library-new-effect-%1.png").arg(tag))));
        }
        if (Workbench *b = view.dockedWorkbench())
            if (EffectDesigner *ed = qobject_cast<EffectDesigner *>(b->effectPane()))
                ed->cancel();
    }
}

void EffectDesigner_Test::thereIsNoSaveAsPreset()
{
    EffectDesigner ed(m_doc, nullptr);
    QVERIFY(ed.findChild<QPushButton *>("edSavePreset") == nullptr);
    for (QPushButton *b : ed.findChildren<QPushButton *>())
        QVERIFY2(!b->text().contains("preset", Qt::CaseInsensitive), qPrintable(b->text()));
}

void EffectDesigner_Test::theEffectsPageListsEveryEffect()
{
    FixtureGroup *towers = group("Towers", 0, 3);
    QLCPalette *phaser = effectPalette(m_doc, "Phaser", "Dimmer Phaser");
    phaser->setPath("Palettes/01-Song/");
    effectPalette(m_doc, "Loose", "Color Chase");
    const quint32 oneOff = m_doc->showTree()->createInlinePalette(QLCPalette::Effect, {}, "One-off");
    EFX *efx = new EFX(m_doc);
    efx->setName("Circle");
    m_doc->addFunction(efx);

    EffectsPage page(m_doc);
    page.designer()->setTryOnGroups({ towers->id() });
    page.resize(1300, 800);
    page.show();
    QVERIFY(QTest::qWaitForWindowExposed(&page));
    const QStringList rows = page.navigatorText();
    QVERIFY2(rows.contains("Effect palettes"), qPrintable(rows.join('\n')));
    QVERIFY(rows.contains("  ✦ Loose"));
    QVERIFY(rows.contains("  01-Song"));
    QVERIFY(rows.contains("    ✦ Phaser"));
    QVERIFY(rows.contains("QLC+ effects"));
    QVERIFY(rows.contains("  Circle [EFX]"));
    for (const QString &r : rows)
        QVERIFY2(!r.contains("One-off"), qPrintable(r));
    Q_UNUSED(oneOff);

    // The bench is ready to design on.
    QVERIFY(page.designer()->draftId() != QLCPalette::invalidId());
    QVERIFY(page.designer()->isBench());

    // A palette: a copy on the bench.
    QVERIFY(page.selectPalette(phaser->id()));
    QCOMPARE(page.designer()->originalId(), phaser->id());
    QVERIFY(page.designer()->isPreviewing());

    // An EFX opens in its own editor; the designer's draft goes.
    const int palettes = m_doc->palettes().count();
    QVERIFY(page.selectFunction(efx->id()));
    QCOMPARE(page.editedFunction(), efx->id());
    QVERIFY(page.findChild<EFXEditor *>() != nullptr);
    QCOMPARE(m_doc->palettes().count(), palettes - 1);

    // + New EFX: on the Try on groups' heads, opened.
    const quint32 made = page.newEfx();
    EFX *fresh = qobject_cast<EFX *>(m_doc->function(made));
    QVERIFY(fresh != nullptr);
    QCOMPARE(fresh->fixtures().count(), 3);
    QCOMPARE(page.editedFunction(), made);
    QTRY_VERIFY(page.navigatorText().contains(QString("  %1 [EFX]").arg(fresh->name())));

    // Filter.
    page.findChild<QLineEdit *>("effectsFilter")->setText("phas");
    const QStringList filtered = page.navigatorText();
    QVERIFY(filtered.contains("    ✦ Phaser"));
    QVERIFY(!filtered.contains("  ✦ Loose"));

    // Another show (File ▸ New): the editor and the draft go first, the Doc
    // deletes what they used.
    page.newEffect();
    QVERIFY(page.designer()->draftId() != QLCPalette::invalidId());
    QVERIFY(page.selectFunction(made));
    m_doc->clearContents();
    QCOMPARE(page.editedFunction(), Function::invalidId());
    QCOMPARE(page.findChild<EFXEditor *>(), nullptr);
    QCOMPARE(page.designer()->draftId(), QLCPalette::invalidId());
    QCOMPARE(page.designer()->previewSceneId(), Function::invalidId());
    page.hide();
}

static QTreeWidgetItem *effectsRow(QTreeWidget *list, const QString &name)
{
    for (QTreeWidgetItemIterator it(list); *it; ++it)
        if ((*it)->text(0) == name)
            return *it;
    return nullptr;
}

/* An item of the canon's menu by name; a submenu (Move to Folder ▸) by its
   name gives its last item (New Folder…). */
static QAction *menuAction(QMenu *menu, const QString &objectName)
{
    for (QAction *a : menu->actions())
    {
        if (a->objectName() == objectName)
            return a;
        if (a->menu() != nullptr && a->menu()->objectName() == objectName && !a->menu()->actions().isEmpty())
            return a->menu()->actions().last();
    }
    return nullptr;
}

void EffectDesigner_Test::escLeavesTheBench()
{
    FixtureGroup *towers = group("Towers", 0, 3);
    Scene *scene = new Scene(m_doc);
    scene->setName("Opened From");
    m_doc->addFunction(scene);
    scene->addFixtureGroup(towers->id());

    EffectDesigner::plugIntoWorkbench();
    ProgrammingManager pm(nullptr, m_doc);
    pm.resize(1500, 900);
    pm.show();
    QVERIFY(QTest::qWaitForWindowExposed(&pm));
    pm.showFunction(scene->id());
    Workbench *bench = pm.workbench();
    QCOMPARE(bench->loadedFunction(), scene->id());

    // The bench, opened with the scene loaded: it is where Esc goes back to.
    QVERIFY(pm.designEffect(QLCPalette::invalidId()));
    QPointer<EffectDesigner> ed = pm.effectDesigner();
    QVERIFY(ed != nullptr);
    const quint32 draft = ed->draftId();
    QVERIFY(m_doc->palette(draft) != nullptr);
    QVERIFY(!bench->findChild<QWidget *>("workbenchColumn")->isVisible());
    QTreeWidget *list = pm.findChild<QTreeWidget *>("buildEffects");
    QVERIFY(list != nullptr);

    QStringList asked;
    bool answer = false;
    bench->setConfirm([&asked, &answer](const QString &, const QString &text) {
        asked << text;
        return answer;
    });

    // Nothing designed yet: Esc leaves at once, nothing asked.
    QVERIFY(!ed->hasUnkeptChanges());
    ed->setFocus(Qt::OtherFocusReason);
    QTest::keyClick(ed, Qt::Key_Escape);
    QVERIFY(asked.isEmpty());
    QTRY_VERIFY(ed.isNull());
    QVERIFY(pm.effectDesigner() == nullptr);
    QTRY_VERIFY(m_doc->palette(draft) == nullptr);      // as Cancel leaves it
    QCOMPARE(bench->loadedFunction(), scene->id());
    QCOMPARE(bench->currentPage(), Workbench::ScenePage);
    QVERIFY(bench->findChild<QWidget *>("workbenchColumn")->isVisible());
    QVERIFY(list->isVisible());                         // Build ▸ Effects as it was

    // An effect designed and not kept: Esc asks first. Keep designing (the
    // default, Esc's too) stays on the bench with the draft.
    QVERIFY(pm.designEffect(QLCPalette::invalidId()));
    ed = pm.effectDesigner();
    QVERIFY(ed != nullptr);
    QVERIFY(ed->pickEffect("Color Chase"));
    QVERIFY(ed->hasUnkeptChanges());
    const quint32 designed = ed->draftId();
    answer = false;
    QTest::keyClick(ed, Qt::Key_Escape);
    QCOMPARE(asked, QStringList({ "Leave the effect designer? This effect hasn't been kept." }));
    QCoreApplication::processEvents();
    QVERIFY(!ed.isNull());
    QCOMPARE(pm.effectDesigner(), ed.data());
    QVERIFY(m_doc->palette(designed) != nullptr);
    QCOMPARE(bench->currentPage(), Workbench::FunctionPage);
    // Leave: gone, back to the scene.
    answer = true;
    QTest::keyClick(ed, Qt::Key_Escape);
    QCOMPARE(asked.size(), 2);
    QTRY_VERIFY(ed.isNull());
    QTRY_VERIFY(m_doc->palette(designed) == nullptr);
    QCOMPARE(bench->loadedFunction(), scene->id());

    // Saved: kept, so Esc leaves without asking.
    QVERIFY(pm.designEffect(QLCPalette::invalidId()));
    ed = pm.effectDesigner();
    QVERIFY(ed->pickEffect("Color Chase"));
    QVERIFY(ed->saveAsPalette("Kept Chase") != QLCPalette::invalidId());
    QTRY_VERIFY(pm.effectDesigner() != nullptr);
    ed = pm.effectDesigner();
    QVERIFY(!ed->hasUnkeptChanges());
    asked.clear();
    QTest::keyClick(ed, Qt::Key_Escape);
    QVERIFY(asked.isEmpty());
    QTRY_VERIFY(pm.effectDesigner() == nullptr);

    // Clicking away is as it was: no question, the draft goes.
    QVERIFY(pm.designEffect(QLCPalette::invalidId()));
    ed = pm.effectDesigner();
    QVERIFY(ed->pickEffect("Color Chase"));
    QVERIFY(ed->hasUnkeptChanges());
    const quint32 dropped = ed->draftId();
    pm.showFunction(scene->id());
    QVERIFY(asked.isEmpty());
    QTRY_VERIFY(ed.isNull());
    QTRY_VERIFY(m_doc->palette(dropped) == nullptr);
    QCOMPARE(bench->loadedFunction(), scene->id());
}

/* Answers every modal box that opens while it lives, noting a question's
   text: a QMessageBox gets Yes, a QInputDialog @a text; the rest rejected. */
class ModalAnswerer final : public QObject
{
public:
    explicit ModalAnswerer(const QString &text = QString())
    {
        connect(&m_timer, &QTimer::timeout, this, [this, text]() {
            QWidget *w = modalOrFixtureEditor();
            if (w == nullptr)
                return;
            if (QMessageBox *mb = qobject_cast<QMessageBox *>(w))
            {
                seen << mb->text();
                if (QAbstractButton *yes = mb->button(QMessageBox::Yes))
                    yes->click();
                else
                    mb->accept();
            }
            else if (QInputDialog *in = qobject_cast<QInputDialog *>(w))
            {
                seen << in->labelText();
                in->setTextValue(text);
                in->accept();
            }
            else if (QDialog *d = qobject_cast<QDialog *>(w))
            {
                seen << QString::fromLatin1(d->metaObject()->className());
                d->reject();
            }
        });
        m_timer.start(20);
    }
    QStringList seen;

private:
    QTimer m_timer;
};

/* A listed (not one-off) palette named @a name. */
static QLCPalette *namedPalette(Doc *doc, const QString &name)
{
    for (QLCPalette *p : doc->palettes())
        if (p->name() == name && !doc->showTree()->isInlinePalette(p->id()))
            return p;
    return nullptr;
}

void EffectDesigner_Test::buildEffectsMakesAndDesignsEffects()
{
    FixtureGroup *towers = group("Towers", 0, 3);
    QLCPalette *phaser = effectPalette(m_doc, "Phaser", "Dimmer Phaser");
    EFX *efx = new EFX(m_doc);
    efx->setName("Circle");
    m_doc->addFunction(efx);

    EffectDesigner::plugIntoWorkbench();            // as the app does
    ProgrammingManager pm(nullptr, m_doc);
    pm.resize(1500, 900);
    pm.show();
    QVERIFY(QTest::qWaitForWindowExposed(&pm));
    pm.setSection(ProgrammingManager::EffectsSection);
    QTreeWidget *list = pm.findChild<QTreeWidget *>("buildEffects");
    QVERIFY(list != nullptr);
    QTRY_VERIFY(effectsRow(list, "Phaser") != nullptr);
    QVERIFY(effectsRow(list, "Circle") != nullptr);

    // + New, with the classic effects in its menu.
    QToolButton *newBtn = pm.findChild<QToolButton *>("buildEffectsNew");
    QVERIFY(newBtn != nullptr && newBtn->isVisible());
    QVERIFY(newBtn->menu() != nullptr);
    QStringList newItems;
    for (QAction *a : newBtn->menu()->actions())
        if (!a->isSeparator())
            newItems << a->objectName();
    QVERIFY2(newItems.contains("buildEffectsNewPalette") && newItems.contains("buildEffectsNewEfx")
             && newItems.contains("buildEffectsNewMatrix"), qPrintable(newItems.join(',')));

    // + New (the button): a new effect in the designer, in the Workbench's
    // editor pane, the layers column out of the way.
    newBtn->click();
    // The same path a docked Show Tree cue's Effect row takes: the
    // Workbench's effect pane factory, on the bench.
    QPointer<EffectDesigner> ed = pm.effectDesigner();
    QVERIFY(ed != nullptr);
    QCOMPARE(pm.workbench()->currentPage(), Workbench::FunctionPage);
    QCOMPARE(pm.workbench()->effectPane(), static_cast<QWidget *>(ed.data()));
    QCOMPARE(pm.workbench()->loadedFunction(), Function::invalidId());
    QVERIFY(ed->isVisible());
    QVERIFY(!pm.workbench()->findChild<QWidget *>("workbenchColumn")->isVisible());
    QCOMPARE(ed->originalId(), QLCPalette::invalidId());
    QVERIFY(ed->draftId() != QLCPalette::invalidId());
    ed->setTryOnGroups({ towers->id() });

    // Designed and saved: listed in Effects, back on the bench.
    QVERIFY(ed->pickEffect("Color Chase"));
    const quint32 saved = ed->saveAsPalette("Chase Saved");
    QVERIFY(m_doc->palette(saved) != nullptr);
    QTRY_VERIFY(effectsRow(list, "Chase Saved") != nullptr);
    QTRY_VERIFY(pm.effectDesigner() != nullptr && pm.effectDesigner()->originalId() == saved);
    QTRY_VERIFY(ed.isNull());                       // a fresh designer on it

    // Clicking an effect palette designs it there.
    QTreeWidgetItem *phaserRow = effectsRow(list, "Phaser");
    QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, list->visualItemRect(phaserRow).center());
    ed = pm.effectDesigner();
    QVERIFY(ed != nullptr);
    QCOMPARE(ed->originalId(), phaser->id());

    // The right-click menu on an effect palette.
    QCoreApplication::processEvents();          // a queued rebuild: rows are new
    QMenu *menu = pm.effectsContextMenu(effectsRow(list, "Phaser"), &pm);
    for (const char *name : { "ctxEditPalette", "ctxDuplicate", "ctxRename", "ctxPaletteMoveToFolder", "ctxDeletePalette" })
        QVERIFY2(menuAction(menu, name) != nullptr, name);
    // New… is empty space's (and + New's), not a row's (the canon).
    QVERIFY(menuAction(menu, "effectsNewEfx") == nullptr);
    QVERIFY(menuAction(menu, "ctxOpenFunction") == nullptr);
    const int before = m_doc->palettes().count();
    menuAction(menu, "ctxDuplicate")->trigger();
    delete menu;
    QTRY_VERIFY(effectsRow(list, "Phaser (copy)") != nullptr);
    QVERIFY(m_doc->palettes().count() > before);
    ed = pm.effectDesigner();
    QVERIFY(ed != nullptr);
    QCOMPARE(m_doc->palette(ed->originalId())->name(), QString("Phaser (copy)"));

    // F2 / Rename: in place.
    QCoreApplication::processEvents();
    effectsRow(list, "Phaser (copy)")->setText(0, "Phaser Two");
    QCOMPARE(m_doc->palette(ed->originalId())->name(), QString("Phaser Two"));

    // On an EFX: Open in editor loads it, the designer's draft goes.
    QCoreApplication::processEvents();
    menu = pm.effectsContextMenu(effectsRow(list, "Circle"), &pm);
    QVERIFY(menuAction(menu, "ctxOpenFunction") != nullptr);
    QVERIFY(menuAction(menu, "ctxEditPalette") == nullptr);
    menuAction(menu, "ctxOpenFunction")->trigger();
    delete menu;
    QCOMPARE(pm.workbench()->loadedFunction(), efx->id());
    QVERIFY(pm.workbench()->effectPane() == nullptr);
    QVERIFY(pm.effectDesigner() == nullptr);
    QVERIFY(pm.workbench()->findChild<QWidget *>("workbenchColumn")->isVisible());
    QTRY_VERIFY(ed.isNull());                       // and its draft with it
    for (QLCPalette *p : m_doc->palettes())
        QVERIFY2(p->name() != "Phaser Two" || !m_doc->showTree()->isInlinePalette(p->id()), "a draft left");

    // Empty space: only the New items. New EFX / RGB Matrix land on the
    // Try on groups and load.
    menu = pm.effectsContextMenu(nullptr, &pm);
    QVERIFY(menuAction(menu, "ctxDeletePalette") == nullptr && menuAction(menu, "ctxDeleteFunction") == nullptr);
    QVERIFY(menuAction(menu, "effectsNewPalette") != nullptr);
    delete menu;
    const quint32 newEfx = pm.newClassicEffect(Function::EFXType);
    EFX *fresh = qobject_cast<EFX *>(m_doc->function(newEfx));
    QVERIFY(fresh != nullptr);
    QCOMPARE(fresh->fixtures().count(), 3);
    QCOMPARE(pm.workbench()->loadedFunction(), newEfx);
    QTRY_VERIFY(effectsRow(list, fresh->name()) != nullptr);
    QCOMPARE(pm.section(), ProgrammingManager::EffectsSection);
    const quint32 newMatrix = pm.newClassicEffect(Function::RGBMatrixType);
    RGBMatrix *matrix = qobject_cast<RGBMatrix *>(m_doc->function(newMatrix));
    QVERIFY(matrix != nullptr);
    QCOMPARE(matrix->fixtureGroup(), towers->id());

    // Move to folder (a function): its path, shown beside it.
    QTRY_VERIFY(effectsRow(list, matrix->name()) != nullptr);
    QCoreApplication::processEvents();
    pm.findChild<QLineEdit *>("buildEffectsFilter")->setText("Phaser");
    QVERIFY(effectsRow(list, "Circle")->isHidden());
    QVERIFY(!effectsRow(list, "Phaser")->isHidden());
    pm.findChild<QLineEdit *>("buildEffectsFilter")->clear();

    // Another show: nothing left behind.
    QVERIFY(pm.designEffect(phaser->id()));
    ed = pm.effectDesigner();
    QVERIFY(ed != nullptr && ed->draftId() != QLCPalette::invalidId());
    m_doc->clearContents();
    QVERIFY(ed.isNull() || ed->draftId() == QLCPalette::invalidId());
    pm.hide();
}

/****************************************************************************
 * Make a layer
 ****************************************************************************/

static const Look *effectLook(const Layer *layer)
{
    if (layer == nullptr)
        return nullptr;
    for (const Look &l : layer->looks)
        if (isEffectKey(l.key))
            return &l;
    return nullptr;
}

void EffectDesigner_Test::makeALayerIntoACue()
{
    FixtureGroup *towers = group("Towers", 0, 3);
    FixtureGroup *truss = group("Truss", 3, 3);
    QLCPalette *phaser = effectPalette(m_doc, "Phaser", "Dimmer Phaser");
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "Verse");
    st->clearUndo();

    EffectDesigner ed(m_doc);
    ed.setTryOnGroups({ towers->id(), truss->id() });
    QToolButton *btn = ed.findChild<QToolButton *>("edMakeLayer");
    QVERIFY(btn != nullptr);
    QVERIFY(!btn->isHidden());                  // the bench has it
    ed.setEffect(QLCPalette::invalidId());
    QVERIFY(!btn->isEnabled());                 // nothing picked yet
    QVERIFY(!ed.whyNoLayer().isEmpty());
    QCOMPARE(ed.makeLayerInCue(c1), invalidId());

    // A saved palette, as it is: the layer plays it by name.
    ed.setEffect(phaser->id());
    QVERIFY(btn->isEnabled());
    QCOMPARE(ed.savedPaletteForLayer(), phaser->id());
    const int palettes = m_doc->palettes().count();
    QSignalSpy made(&ed, &EffectDesigner::layerMade);
    const quint32 l1 = ed.makeLayerInCue(c1);
    QVERIFY(l1 != invalidId());
    QCOMPARE(made.count(), 1);
    QCOMPARE(made.first().at(0).toUInt(), c1);
    QCOMPARE(made.first().at(1).toUInt(), l1);
    QCOMPARE(made.first().at(3).toUInt(), phaser->id());
    const Layer *layer = st->cue(c1)->layer(l1);
    QVERIFY(layer != nullptr);
    QCOMPARE(layer->target.groups, QList<quint32>({ towers->id(), truss->id() }));
    QVERIFY(effectLook(layer) != nullptr);
    QCOMPARE(effectLook(layer)->palettes, QList<quint32>({ phaser->id() }));
    QCOMPARE(m_doc->palettes().count(), palettes);      // nothing new
    QVERIFY(layerScene(m_doc, c1)->palettes().contains(phaser->id()));
    // The bench goes on, as it was.
    QVERIFY(ed.draft() != nullptr);
    QCOMPARE(ed.originalId(), phaser->id());

    // One step: undo takes the layer and its look, redo brings them back.
    QVERIFY(st->undoText().contains("Make a layer"));
    QVERIFY(st->undo());
    QCOMPARE(st->cue(c1)->layer(l1), nullptr);
    QVERIFY(!st->canUndo());
    QVERIFY(st->redo());
    QVERIFY(effectLook(st->cue(c1)->layer(l1)) != nullptr);
    QCOMPARE(effectLook(st->cue(c1)->layer(l1))->palettes, QList<quint32>({ phaser->id() }));

    // Changed on the bench: a one-off copy, named for the cue; the bench
    // keeps designing its own draft.
    ed.draft()->setEffectParamValue("speed", 9);
    QVERIFY(ed.isModified());
    QCOMPARE(ed.savedPaletteForLayer(), QLCPalette::invalidId());
    const quint32 l2 = ed.makeLayerInCue(c1);
    QVERIFY(l2 != invalidId() && l2 != l1);
    const Look *look = effectLook(st->cue(c1)->layer(l2));
    QVERIFY(look != nullptr);
    const quint32 oneOff = look->palettes.value(0);
    QVERIFY(oneOff != phaser->id() && oneOff != ed.draftId());
    QVERIFY(st->isInlinePalette(oneOff));
    QVERIFY2(m_doc->palette(oneOff)->name().startsWith("Dimmer Phaser · 1 Verse"),
             qPrintable(m_doc->palette(oneOff)->name()));
    QCOMPARE(m_doc->palette(oneOff)->effectParamValues().value("speed"), 9.0);
    QVERIFY(m_doc->palette(ed.draftId()) != nullptr);
    QCOMPARE(phaser->effectParamValues().value("speed", 0.0), 0.0);     // the palette untouched
    QVERIFY(st->undo());
    QCOMPARE(st->cue(c1)->layer(l2), nullptr);
    QVERIFY(st->redo());
    look = effectLook(st->cue(c1)->layer(l2));
    QVERIFY(look != nullptr);
    QCOMPARE(look->palettes, QList<quint32>({ oneOff }));
    QVERIFY(m_doc->palette(oneOff) != nullptr);
    QCOMPARE(m_doc->palette(oneOff)->effectParamValues().value("speed"), 9.0);

    // Where you came from: the button goes there, the menu says so first.
    ed.setCameFrom(c1, Function::invalidId());
    QCOMPARE(btn->popupMode(), QToolButton::MenuButtonPopup);
    QVERIFY2(btn->text().contains("1 Verse"), qPrintable(btn->text()));
    QMenu *menu = ed.makeLayerMenu();
    QAction *from = menu->findChild<QAction *>("edLayerCameFrom");
    QVERIFY(from != nullptr && from->isEnabled());
    QVERIFY(menu->findChild<QAction *>("edLayerPickScene") != nullptr);
    QVERIFY(menu->findChild<QAction *>("edLayerNewScene") != nullptr);
    QAction *treeCue = menu->findChild<QAction *>("edLayerTreeCue");
    QVERIFY(treeCue != nullptr && !treeCue->isEnabled());   // no Show Tree here
    const int layers = st->cue(c1)->layers.count();
    btn->click();
    QCOMPARE(st->cue(c1)->layers.count(), layers + 1);

    // A layer's designer has none (it is the layer).
    Target t;
    t.groups << towers->id();
    EffectDesigner designer(m_doc);
    EffectLayerHost dlg(m_doc, &designer, c1, l1, t);
    QVERIFY(dlg.designer()->findChild<QToolButton *>("edMakeLayer")->isHidden());
}

void EffectDesigner_Test::makeALayerIntoAScene()
{
    FixtureGroup *towers = group("Towers", 0, 3);
    Scene *scene = new Scene(m_doc);
    scene->setName("Verse wash");
    m_doc->addFunction(scene);
    PaletteOps *ops = m_doc->paletteOps();
    ShowTreeController *st = m_doc->showTree();

    EffectDesigner ed(m_doc);
    ed.setTryOnGroups({ towers->id() });
    ed.setEffect(QLCPalette::invalidId());
    QVERIFY(ed.pickEffect("Dimmer Phaser"));
    QCOMPARE(ed.savedPaletteForLayer(), QLCPalette::invalidId());   // never saved

    QSignalSpy made(&ed, &EffectDesigner::layerMade);
    QVERIFY(ed.makeLayerInScene(scene->id()));
    QCOMPARE(made.count(), 1);
    QCOMPARE(made.first().at(2).toUInt(), scene->id());
    const quint32 oneOff = made.first().at(3).toUInt();
    QVERIFY(st->isInlinePalette(oneOff));
    QVERIFY(oneOff != ed.draftId());
    QCOMPARE(scene->fixtureGroups(), QList<quint32>({ towers->id() }));
    QCOMPARE(scene->palettes(), QList<quint32>({ oneOff }));
    QVERIFY2(m_doc->palette(oneOff)->name().endsWith("· Verse wash"), qPrintable(m_doc->palette(oneOff)->name()));
    QVERIFY(ops->undoText().contains("make a layer"));

    // Undo: the scene as it was; redo: back.
    QVERIFY(ops->undo());
    QVERIFY(scene->fixtureGroups().isEmpty());
    QVERIFY(scene->palettes().isEmpty());
    QVERIFY(ops->redo());
    QCOMPARE(scene->fixtureGroups(), QList<quint32>({ towers->id() }));
    QCOMPARE(scene->palettes(), QList<quint32>({ oneOff }));
    QCOMPARE(m_doc->palette(oneOff)->type(), QLCPalette::Effect);

    // The scene keeps it across a bake (an edit in the tree)...
    st->addProduction("Another");
    QVERIFY(m_doc->palette(oneOff) != nullptr);
    // ...and so does a step that took it out, while undo can put it back.
    QVERIFY(ops->sceneStep("remove look", { scene->id() }, [&]() {
        scene->removePalette(oneOff);
        return true;
    }));
    st->addProduction("Third");
    QVERIFY(m_doc->palette(oneOff) != nullptr);
    QVERIFY(ops->undo());
    QCOMPARE(scene->palettes(), QList<quint32>({ oneOff }));

    // Again into the same scene: the groups it has aren't doubled.
    QVERIFY(ed.makeLayerInScene(scene->id()));
    QCOMPARE(scene->fixtureGroups(), QList<quint32>({ towers->id() }));
    QCOMPARE(scene->palettes().count(), 2);

    // Not into the tree's own scenes, nor the preview's.
    QVERIFY(!ed.makeLayerInScene(ed.previewSceneId()));
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "One");
    Target t;
    t.groups << towers->id();
    QLCPalette *full = new QLCPalette(QLCPalette::Dimmer, m_doc);
    full->setName("Full");
    full->setValue(255);
    m_doc->addPalette(full);
    st->setLayerLook(c1, st->addLayer(c1, t), st->lookForPalette(full->id()));
    const Scene *generated = layerScene(m_doc, c1);
    QVERIFY(generated != nullptr);
    QVERIFY(!ed.makeLayerInScene(generated->id()));
}

void EffectDesigner_Test::makeALayerIntoANewScene()
{
    FixtureGroup *towers = group("Towers", 0, 3);
    QLCPalette *phaser = effectPalette(m_doc, "Phaser", "Dimmer Phaser");
    PaletteOps *ops = m_doc->paletteOps();

    EffectDesigner ed(m_doc);
    ed.setTryOnGroups({ towers->id() });
    ed.setEffect(phaser->id());
    const int functions = m_doc->functions().count();
    const quint32 sid = ed.makeLayerInNewScene("Phaser on Towers");
    Scene *scene = qobject_cast<Scene *>(m_doc->function(sid));
    QVERIFY(scene != nullptr);
    QVERIFY(scene->isVisible());
    QCOMPARE(scene->name(), QString("Phaser on Towers"));
    QCOMPARE(scene->fixtureGroups(), QList<quint32>({ towers->id() }));
    QCOMPARE(scene->palettes(), QList<quint32>({ phaser->id() }));
    QCOMPARE(m_doc->functions().count(), functions + 1);

    QVERIFY(ops->undo());
    QCOMPARE(m_doc->function(sid), nullptr);
    QVERIFY(ops->redo());
    scene = qobject_cast<Scene *>(m_doc->function(sid));
    QVERIFY(scene != nullptr);
    QCOMPARE(scene->name(), QString("Phaser on Towers"));
    QCOMPARE(scene->palettes(), QList<quint32>({ phaser->id() }));

    // No Try on groups: nothing to make it on.
    ed.setTryOnGroups({});
    QVERIFY(!ed.whyNoLayer().isEmpty());
    QCOMPARE(ed.makeLayerInNewScene("Nothing"), Function::invalidId());
}

void EffectDesigner_Test::makeALayerFromTheWorkbench()
{
    FixtureGroup *towers = group("Towers", 0, 3);
    QLCPalette *phaser = effectPalette(m_doc, "Phaser", "Dimmer Phaser");
    Scene *scene = new Scene(m_doc);
    scene->setName("Verse wash");
    m_doc->addFunction(scene);
    ShowTreeController *st = m_doc->showTree();
    const quint32 list = st->addCueList(st->addProduction("P"), "L", ListMode::NonTracking);
    const quint32 c1 = st->addCue(list, -1, "Chorus");

    EffectDesigner::plugIntoWorkbench();
    ShowTreeView view(nullptr, m_doc);
    view.resize(1000, 700);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view));
    QVERIFY(view.selectNode(c1));

    ProgrammingManager pm(nullptr, m_doc);
    pm.resize(1500, 900);
    pm.show();
    QVERIFY(QTest::qWaitForWindowExposed(&pm));

    // The scene loaded, then an effect designed: the bench remembers it.
    pm.showFunction(scene->id());
    QCOMPARE(pm.workbench()->loadedFunction(), scene->id());
    QVERIFY(pm.designEffect(phaser->id()));
    QPointer<EffectDesigner> ed = pm.effectDesigner();
    QVERIFY(ed != nullptr);
    QCOMPARE(ed->cameFromScene(), scene->id());
    ed->setTryOnGroups({ towers->id() });
    QToolButton *btn = ed->findChild<QToolButton *>("edMakeLayer");
    QVERIFY(btn->isVisible() && btn->isEnabled());
    QVERIFY2(btn->text().contains("Verse wash"), qPrintable(btn->text()));

    // Another effect on the same bench: still where it came from.
    QVERIFY(pm.designEffect(QLCPalette::invalidId()));
    ed = pm.effectDesigner();
    QCOMPARE(ed->cameFromScene(), scene->id());
    QVERIFY(pm.designEffect(phaser->id()));
    ed = pm.effectDesigner();
    ed->setTryOnGroups({ towers->id() });

    // The Show Tree's selected cue is offered too.
    QMenu *menu = ed->makeLayerMenu();
    QAction *treeCue = menu->findChild<QAction *>("edLayerTreeCue");
    QVERIFY(treeCue != nullptr && treeCue->isEnabled());
    QVERIFY2(treeCue->text().contains("1 Chorus"), qPrintable(treeCue->text()));
    treeCue->trigger();
    QCOMPARE(st->cue(c1)->layers.count(), 1);
    const quint32 l1 = st->cue(c1)->layers.first().id;
    // ...and its new layer is selected there.
    QTRY_COMPARE(view.currentId(), l1);
    QCOMPARE(view.currentCueId(), c1);

    // The button: into the scene it came from, loaded with the look selected.
    ed = pm.effectDesigner();
    QVERIFY(ed != nullptr);
    btn = ed->findChild<QToolButton *>("edMakeLayer");
    btn->click();
    QCOMPARE(scene->palettes(), QList<quint32>({ phaser->id() }));
    QCOMPARE(scene->fixtureGroups(), QList<quint32>({ towers->id() }));
    QTRY_COMPARE(pm.workbench()->loadedFunction(), scene->id());
    QTRY_VERIFY(ed.isNull());                       // the bench made way for it
    const ProgrammingOutline::Row row = ProgrammingOutline::rowOf(pm.workbench()->rows()->currentItem());
    QCOMPARE(row.kind, int(ProgrammingOutline::PaletteRow));
    QCOMPARE(row.id, phaser->id());
    QCOMPARE(pm.workbench()->currentPaletteId(), phaser->id());

    // Undo (Build's history) takes it out again.
    QVERIFY(m_doc->paletteOps()->undo());
    QVERIFY(scene->palettes().isEmpty());

    const QString shots = qEnvironmentVariable("QLC_EFFECTDESIGNER_SHOTS");
    if (!shots.isEmpty())
    {
        QDir().mkpath(shots);
        QVERIFY(pm.designEffect(phaser->id()));
        pm.effectDesigner()->setTryOnGroups({ towers->id() });
        QMenu *m = pm.effectDesigner()->makeLayerMenu();
        QToolButton *b = pm.effectDesigner()->findChild<QToolButton *>("edMakeLayer");
        m->popup(b->mapToGlobal(QPoint(0, b->height())));
        QTest::qWait(300);
        QPixmap shot = pm.grab();
        QPainter paint(&shot);
        paint.drawPixmap(pm.mapFromGlobal(m->pos()), m->grab());
        paint.end();
        QVERIFY(shot.save(QDir(shots).filePath("make-a-layer.png")));
        m->hide();
    }
    pm.hide();
    view.hide();
}

static FixtureGroup *groupNamed(Doc *doc, const QString &name)
{
    for (FixtureGroup *g : doc->fixtureGroups())
        if (g->name() == name)
            return g;
    return nullptr;
}

void EffectDesigner_Test::picturesOfARealShow()
{
    const QString path = qEnvironmentVariable("QLC_EFFECTDESIGNER_SHOW");
    const QString shots = qEnvironmentVariable("QLC_EFFECTDESIGNER_SHOTS");
    if (path.isEmpty() || shots.isEmpty())
        QSKIP("set QLC_EFFECTDESIGNER_SHOW and QLC_EFFECTDESIGNER_SHOTS to picture a real show");

    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QXmlStreamReader r(&file);
    bool loaded = false;
    while (!r.atEnd() && !loaded)
        if (r.readNextStartElement() && r.name() == QLatin1String("Engine"))
            loaded = m_doc->loadXML(r, false);
    QVERIFY(loaded);
    QDir().mkpath(shots);
    ShowTreeController *st = m_doc->showTree();

    // A layer on AT-W-ALL (else the first group layer there is).
    const FixtureGroup *atw = groupNamed(m_doc, qEnvironmentVariable("QLC_EFFECTDESIGNER_GROUP", "AT-W-ALL"));
    quint32 cueId = invalidId(), layerId = invalidId();
    Target target;
    for (const Production &p : st->productions())
        for (const CueList &l : p.lists)
            for (const Cue &c : l.cues)
                for (const Layer &layer : c.layers)
                    if (cueId == invalidId() && !layer.target.isOpaque()
                        && (atw == nullptr || layer.target.groups.contains(atw->id())))
                    {
                        cueId = c.id;
                        layerId = layer.id;
                        target = layer.target;
                    }
    QVERIFY2(cueId != invalidId(), "the show has no Show Tree layer on that group");
    {
        // Board Q263: the layer's designer is the docked Workbench's pane.
        EffectDesigner designer(m_doc);
        EffectLayerHost dlg(m_doc, &designer, cueId, layerId, target);
        designer.resize(1400, 860);
        designer.show();
        QVERIFY(QTest::qWaitForWindowExposed(&designer));
        QVERIFY(dlg.designer()->pickEffect(qEnvironmentVariable("QLC_EFFECTDESIGNER_EFFECT", "Color Chase")));
        for (int i = 0; i < 20; ++i)
        {
            QTest::qWait(50);
            dlg.designer()->browser()->update();
        }
        QVERIFY(designer.grab().save(QDir(shots).filePath("effect-designer-layer.png")));
        dlg.designer()->cancel();
    }

    // The bench: Window ▸ Effects, trying a matrix effect on the XL-450s.
    const FixtureGroup *xl = groupNamed(m_doc, qEnvironmentVariable("QLC_EFFECTDESIGNER_BENCH", "TrussC-RGB"));
    for (FixtureGroup *g : xl != nullptr ? QList<FixtureGroup *>() : m_doc->fixtureGroups())
    {
        bool all = !g->fixtureList().isEmpty();
        for (quint32 f : g->fixtureList())
        {
            const Fixture *fx = m_doc->fixture(f);
            all = all && fx != nullptr && fx->fixtureDef() != nullptr && fx->fixtureDef()->model() == "XL-450";
        }
        if (all && (xl == nullptr || g->fixtureList().count() > xl->fixtureList().count()))
            xl = g;
    }
    EffectsPage page(m_doc);
    if (xl != nullptr)
        page.designer()->setTryOnGroups({ xl->id() });
    page.resize(1500, 880);
    page.show();
    QVERIFY(QTest::qWaitForWindowExposed(&page));
    QVERIFY(page.designer()->pickEffect(qEnvironmentVariable("QLC_EFFECTDESIGNER_MATRIX", "Matrix Fire")));
    for (int i = 0; i < 20; ++i)
        QTest::qWait(50);
    QVERIFY(page.grab().save(QDir(shots).filePath("effects-page-bench.png")));
    page.designer()->cancel();
    page.hide();

    // Build ▸ Effects: the designer in the Workbench, and the right-click menu.
    EffectDesigner::plugIntoWorkbench();
    ProgrammingManager pm(nullptr, m_doc);
    pm.resize(1600, 940);
    pm.show();
    QVERIFY(QTest::qWaitForWindowExposed(&pm));
    pm.designEffect(QLCPalette::invalidId());
    if (xl != nullptr)
        pm.effectDesigner()->setTryOnGroups({ xl->id() });
    QVERIFY(pm.effectDesigner()->pickEffect(qEnvironmentVariable("QLC_EFFECTDESIGNER_MATRIX", "Matrix Fire")));
    for (int i = 0; i < 20; ++i)
        QTest::qWait(50);
    QVERIFY(pm.grab().save(QDir(shots).filePath("build-effects-designer.png")));
    {
        QTreeWidget *list = pm.findChild<QTreeWidget *>("buildEffects");
        QTreeWidgetItem *row = nullptr;
        for (QTreeWidgetItemIterator it(list); *it && row == nullptr; ++it)
            if ((*it)->flags() & Qt::ItemIsSelectable)
                row = *it;
        QMenu *menu = pm.effectsContextMenu(row, &pm);
        const QRect r = list->visualItemRect(row);
        menu->popup(list->viewport()->mapToGlobal(r.center()));
        QTest::qWait(200);
        // The window and the menu, one picture.
        QPixmap shot = pm.grab();
        QPainter paint(&shot);
        paint.drawPixmap(pm.mapFromGlobal(menu->pos()), menu->grab());
        paint.end();
        QVERIFY(shot.save(QDir(shots).filePath("build-effects-menu.png")));
        menu->hide();
        delete menu;
    }

    // Make a layer, on the real show: its menu, then into a cue and into a
    // new scene, each taken back by its undo.
    {
        EffectDesigner *ed = pm.effectDesigner();
        QToolButton *b = ed->findChild<QToolButton *>("edMakeLayer");
        QVERIFY(b != nullptr && b->isVisible());
        QMenu *m = ed->makeLayerMenu();
        m->popup(b->mapToGlobal(QPoint(0, b->height())));
        QTest::qWait(200);
        QPixmap shot = pm.grab();
        QPainter paint(&shot);
        paint.drawPixmap(pm.mapFromGlobal(m->pos()), m->grab());
        paint.end();
        QVERIFY(shot.save(QDir(shots).filePath("build-make-a-layer.png")));
        m->hide();

        quint32 firstCue = invalidId();
        for (const Production &p : st->productions())
            for (const CueList &l : p.lists)
                if (firstCue == invalidId() && !l.cues.isEmpty())
                    firstCue = l.cues.first().id;
        if (firstCue != invalidId())
        {
            const int layers = st->cue(firstCue)->layers.count();
            const quint32 lid = ed->makeLayerInCue(firstCue);
            QVERIFY(lid != invalidId());
            QCOMPARE(st->cue(firstCue)->layers.count(), layers + 1);
            QVERIFY(st->undo());
            QCOMPARE(st->cue(firstCue)->layers.count(), layers);
        }
        const quint32 sid = ed->makeLayerInNewScene("Make a layer (test)");
        QVERIFY(qobject_cast<Scene *>(m_doc->function(sid)) != nullptr);
        QVERIFY(m_doc->paletteOps()->undo());
        QCOMPARE(m_doc->function(sid), nullptr);
    }
    QTest::qWait(50);
    if (pm.effectDesigner() != nullptr)
        pm.effectDesigner()->cancel();
    pm.hide();
}

QTEST_MAIN(EffectDesigner_Test)

void EffectDesigner_Test::buildEffectsRightClickActionsChangeTheShow()
{
    FixtureGroup *towers = group("Towers", 0, 3);
    QLCPalette *phaser = effectPalette(m_doc, "Phaser", "Dimmer Phaser");
    const quint32 phaserId = phaser->id();
    EFX *efx = new EFX(m_doc);
    efx->setName("Circle");
    m_doc->addFunction(efx);
    const quint32 efxId = efx->id();
    Scene *song = new Scene(m_doc);
    song->setName("01-01.01-Towers");
    song->addFixtureGroup(towers->id());
    song->addPalette(phaserId);
    m_doc->addFunction(song);
    Collection *shout = new Collection(m_doc);
    shout->setName("0.0.4-SHOUT");
    m_doc->addFunction(shout);
    shout->addFunction(efxId);

    EffectDesigner::plugIntoWorkbench();            // as the app does
    ProgrammingManager pm(nullptr, m_doc);
    pm.resize(1500, 900);
    pm.show();
    QVERIFY(QTest::qWaitForWindowExposed(&pm));
    pm.setSection(ProgrammingManager::EffectsSection);
    QTreeWidget *list = pm.findChild<QTreeWidget *>("buildEffects");
    QVERIFY(list != nullptr);
    ShowTreeController *st = m_doc->showTree();
    QTRY_VERIFY(effectsRow(list, "Phaser") != nullptr && effectsRow(list, "Circle") != nullptr);

    // The row's right-click menu, one action run from it.
    auto run = [&](const QString &row, const char *action) {
        QCoreApplication::processEvents();          // a queued rebuild: rows are new
        QTreeWidgetItem *item = effectsRow(list, row);
        if (item == nullptr)
            return false;
        QMenu *menu = pm.effectsContextMenu(item, &pm);
        QAction *a = menuAction(menu, action);
        if (a != nullptr)
            a->trigger();
        delete menu;
        return a != nullptr;
    };
    // Rename: its in-place editor, typed in and committed.
    auto rename = [&](const QString &row, const QString &name) {
        if (!run(row, "ctxRename"))
            return false;
        QLineEdit *editor = nullptr;
        for (QLineEdit *e : list->viewport()->findChildren<QLineEdit *>())
            if (e->isVisible())
                editor = e;
        if (editor == nullptr)
            return false;
        editor->setText(name);
        QTest::keyClick(editor, Qt::Key_Return);
        QCoreApplication::processEvents();
        return true;
    };

    /* An effect palette. */

    // Duplicate: a copy, one step; ⌘Z takes it away.
    QString undoBefore = pm.undoText();
    QVERIFY(run("Phaser", "ctxDuplicate"));
    QTRY_VERIFY(namedPalette(m_doc, "Phaser (copy)") != nullptr);
    QVERIFY(pm.undoText() != undoBefore);
    QVERIFY(st->undoShared());
    QVERIFY(namedPalette(m_doc, "Phaser (copy)") == nullptr);
    QCOMPARE(pm.undoText(), undoBefore);
    QVERIFY(m_doc->palette(phaserId) != nullptr);

    // Rename (F2 in place), one step.
    QVERIFY(rename("Phaser", "Phaser Prime"));
    QCOMPARE(m_doc->palette(phaserId)->name(), QString("Phaser Prime"));
    QVERIFY(pm.undoText() != undoBefore);
    QVERIFY(st->undoShared());
    QCOMPARE(m_doc->palette(phaserId)->name(), QString("Phaser"));
    QCOMPARE(pm.undoText(), undoBefore);

    // Move to folder…, one step.
    {
        ModalAnswerer folder("01-Song");
        QVERIFY(run("Phaser", "ctxPaletteMoveToFolder"));
        QCOMPARE(folder.seen.count(), 1);
    }
    QCOMPARE(PaletteOps::folderOf(m_doc->palette(phaserId)), QString("01-Song"));
    QVERIFY(pm.undoText() != undoBefore);
    QVERIFY(st->undoShared());
    QCOMPARE(PaletteOps::folderOf(m_doc->palette(phaserId)), QString());
    QCOMPARE(pm.undoText(), undoBefore);

    // Delete: the question names the scene using it; one step brings it
    // back, in that scene.
    {
        ModalAnswerer yes;
        QVERIFY(run("Phaser", "ctxDeletePalette"));
        QCOMPARE(yes.seen.count(), 1);
        QVERIFY2(yes.seen.first().contains("01-01.01-Towers"), qPrintable(yes.seen.first()));
    }
    QVERIFY(m_doc->palette(phaserId) == nullptr);
    QVERIFY(!song->palettes().contains(phaserId));
    QTRY_VERIFY(effectsRow(list, "Phaser") == nullptr);
    QVERIFY(pm.undoText() != undoBefore);
    QVERIFY(st->undoShared());
    QVERIFY(m_doc->palette(phaserId) != nullptr);
    QCOMPARE(song->palettes(), QList<quint32>({ phaserId }));
    QCOMPARE(pm.undoText(), undoBefore);

    /* An EFX. */

    // Rename, one step.
    QTRY_VERIFY(effectsRow(list, "Circle") != nullptr);
    QVERIFY(rename("Circle", "Orbit"));
    QCOMPARE(efx->name(), QString("Orbit"));
    QVERIFY(pm.undoText() != undoBefore);
    QVERIFY(st->undoShared());
    QCOMPARE(m_doc->function(efxId)->name(), QString("Circle"));
    QCOMPARE(pm.undoText(), undoBefore);

    // Move to folder…, one step.
    {
        ModalAnswerer folder("Act 1");
        QVERIFY(run("Circle", "ctxFunctionMoveToFolder"));
        QCOMPARE(folder.seen.count(), 1);
    }
    QCOMPARE(m_doc->function(efxId)->path(true), QString("Act 1"));
    QVERIFY(pm.undoText() != undoBefore);
    QVERIFY(st->undoShared());
    QCOMPARE(m_doc->function(efxId)->path(true), QString());
    QCOMPARE(pm.undoText(), undoBefore);

    // Duplicate: a copy beside it, loaded.
    const int functions = m_doc->functions().count();
    QVERIFY(run("Circle", "ctxDuplicate"));
    QCOMPARE(m_doc->functions().count(), functions + 1);
    const quint32 copyId = pm.workbench()->loadedFunction();
    QVERIFY(copyId != efxId && qobject_cast<EFX *>(m_doc->function(copyId)) != nullptr);
    QVERIFY(m_doc->function(copyId)->name() != "Circle");
    // One step: ⌘Z takes the copy away, ⌘⇧Z brings it back with its id.
    QVERIFY(pm.undoText() != undoBefore);
    QVERIFY(st->undoShared());
    QVERIFY(m_doc->function(copyId) == nullptr);
    QCOMPARE(pm.undoText(), undoBefore);
    QVERIFY(st->redoShared());
    QVERIFY(qobject_cast<EFX *>(m_doc->function(copyId)) != nullptr);
    QVERIFY(st->undoShared());
    QVERIFY(m_doc->function(copyId) == nullptr);
    undoBefore = pm.undoText();

    // Delete: the question names the collection using it.
    {
        ModalAnswerer yes;
        QVERIFY(run("Circle", "ctxDeleteFunction"));
        QCOMPARE(yes.seen.count(), 1);
        QVERIFY2(yes.seen.first().contains("0.0.4-SHOUT"), qPrintable(yes.seen.first()));
    }
    QVERIFY(m_doc->function(efxId) == nullptr);
    QVERIFY(shout->functions().isEmpty());
    // One step: ⌘Z brings it back, with its id, in the collection.
    QVERIFY(pm.undoText() != undoBefore);
    QVERIFY(st->undoShared());
    QVERIFY(qobject_cast<EFX *>(m_doc->function(efxId)) != nullptr);
    QCOMPARE(m_doc->function(efxId)->name(), QString("Circle"));
    QCOMPARE(shout->functions(), QList<quint32>({ efxId }));
    QCOMPARE(pm.undoText(), undoBefore);
    QVERIFY(st->redoShared());
    QVERIFY(m_doc->function(efxId) == nullptr);
    QVERIFY(shout->functions().isEmpty());
    pm.hide();
}

void EffectDesigner_Test::buildEffectsRightClickOnAnRgbMatrix()
{
    FixtureGroup *towers = group("Towers", 0, 3);
    RGBMatrix *matrix = new RGBMatrix(m_doc);
    matrix->setName("Rainbow Wall");
    matrix->setFixtureGroup(towers->id());
    m_doc->addFunction(matrix);
    const quint32 matrixId = matrix->id();
    Collection *shout = new Collection(m_doc);
    shout->setName("0.0.5-WALL");
    m_doc->addFunction(shout);
    shout->addFunction(matrixId);

    EffectDesigner::plugIntoWorkbench();            // as the app does
    ProgrammingManager pm(nullptr, m_doc);
    pm.resize(1500, 900);
    pm.show();
    QVERIFY(QTest::qWaitForWindowExposed(&pm));
    pm.setSection(ProgrammingManager::EffectsSection);
    QTreeWidget *list = pm.findChild<QTreeWidget *>("buildEffects");
    QVERIFY(list != nullptr);
    ShowTreeController *st = m_doc->showTree();
    QTRY_VERIFY(effectsRow(list, "Rainbow Wall") != nullptr);

    auto run = [&](const QString &row, const char *action) {
        QCoreApplication::processEvents();          // a queued rebuild: rows are new
        QTreeWidgetItem *item = effectsRow(list, row);
        if (item == nullptr)
            return false;
        QMenu *menu = pm.effectsContextMenu(item, &pm);
        QAction *a = menuAction(menu, action);
        if (a != nullptr)
            a->trigger();
        delete menu;
        return a != nullptr;
    };

    // Duplicate: a matrix beside it, one step; undo takes it, redo brings it
    // back with its id.
    QString undoBefore = pm.undoText();
    const int functions = m_doc->functions().count();
    QVERIFY(run("Rainbow Wall", "ctxDuplicate"));
    QCOMPARE(m_doc->functions().count(), functions + 1);
    quint32 copyId = Function::invalidId();
    foreach (Function *f, m_doc->functions())
        if (f->type() == Function::RGBMatrixType && f->id() != matrixId)
            copyId = f->id();
    QVERIFY(copyId != Function::invalidId());
    QCOMPARE(qobject_cast<RGBMatrix *>(m_doc->function(copyId))->fixtureGroup(), towers->id());
    QVERIFY(pm.undoText() != undoBefore);
    QVERIFY(st->undoShared());
    QVERIFY(m_doc->function(copyId) == nullptr);
    QCOMPARE(m_doc->functions().count(), functions);
    QCOMPARE(pm.undoText(), undoBefore);
    QVERIFY(st->redoShared());
    QVERIFY(qobject_cast<RGBMatrix *>(m_doc->function(copyId)) != nullptr);
    QVERIFY(st->undoShared());
    QVERIFY(m_doc->function(copyId) == nullptr);
    undoBefore = pm.undoText();

    // Delete: the question names the collection using it; one step back,
    // with its id, in the collection; redo deletes it again.
    QTRY_VERIFY(effectsRow(list, "Rainbow Wall") != nullptr);
    {
        ModalAnswerer yes;
        QVERIFY(run("Rainbow Wall", "ctxDeleteFunction"));
        QCOMPARE(yes.seen.count(), 1);
        QVERIFY2(yes.seen.first().contains("0.0.5-WALL"), qPrintable(yes.seen.first()));
    }
    QVERIFY(m_doc->function(matrixId) == nullptr);
    QVERIFY(shout->functions().isEmpty());
    QTRY_VERIFY(effectsRow(list, "Rainbow Wall") == nullptr);
    QVERIFY(pm.undoText() != undoBefore);
    QVERIFY(st->undoShared());
    RGBMatrix *back = qobject_cast<RGBMatrix *>(m_doc->function(matrixId));
    QVERIFY(back != nullptr);
    QCOMPARE(back->name(), QString("Rainbow Wall"));
    QCOMPARE(back->fixtureGroup(), towers->id());
    QCOMPARE(shout->functions(), QList<quint32>({ matrixId }));
    QCOMPARE(pm.undoText(), undoBefore);
    QTRY_VERIFY(effectsRow(list, "Rainbow Wall") != nullptr);
    QVERIFY(st->redoShared());
    QVERIFY(m_doc->function(matrixId) == nullptr);
    QVERIFY(shout->functions().isEmpty());
    pm.hide();
}
