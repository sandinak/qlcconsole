/*
  Q Light Controller Plus - Test Unit
  targetfollowslight_test.cpp

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt
*/

#include <QtTest>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QDoubleSpinBox>
#include <functional>

#include "../../../engine/test/common/stdprelude.h"
#define protected public
#define private public
#include "monitor.h"
#include "monitorgraphicsview.h"
#include "monitorfixtureitem.h"
#include "targetitem.h"
#include "platformitem.h"
#undef private
#undef protected

#include "targetfollowslight_test.h"
#include "monitorproperties.h"
#include "qlcfixturedefcache.h"
#include "qlcfixturemode.h"
#include "qlcfixturedef.h"
#include "qlcchannel.h"
#include "stageplatform.h"
#include "floorfollow.h"
#include "stagetarget.h"
#include "fixture.h"
#include "truss.h"
#include "doc.h"

namespace
{

/* Pixels a metre is drawn on the plot (the view is never shown, so its
   size is whatever the layout gave it). */
double g_ppm = 1.0;


/* An uplight: colour, no pan or tilt, 150 x 200 mm -- what the Follows list
   calls a floor light. */
QLCFixtureDef *uplightDef(Doc *doc)
{
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer("Test");
    def->setModel("Uplight");
    def->setType(QLCFixtureDef::ColorChanger);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName("std");
    const char *names[] = { "Red", "Green", "Blue" };
    const QLCChannel::PrimaryColour colours[] = { QLCChannel::Red, QLCChannel::Green, QLCChannel::Blue };
    QLCFixtureHead head;
    for (int k = 0; k < 3; ++k)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(names[k]);
        ch->setGroup(QLCChannel::Intensity);
        ch->setColour(colours[k]);
        def->addChannel(ch);
        mode->insertChannel(ch, quint32(k));
        head.addChannel(quint32(k));
    }
    mode->insertHead(-1, head);
    QLCPhysical ph = mode->physical();
    ph.setWidth(150);
    ph.setHeight(200);
    ph.setDepth(150);
    mode->setPhysical(ph);
    def->addMode(mode);
    doc->fixtureDefCache()->addFixtureDef(def);
    return def;
}

/* A riser, with an uplight standing on its deck (as the bench show's
   fountain lights stand on theirs), and the Studio's top view of it. */
struct Rig
{
    Doc doc { nullptr };
    StagePlatform *riser = nullptr;
    Fixture *light = nullptr;
    QWidget parent;
    Monitor *mon = nullptr;
    MonitorGraphicsView *gv = nullptr;

    explicit Rig(bool onFace = false)
    {
        MonitorProperties *props = doc.monitorProperties();
        props->setGridUnits(MonitorProperties::Meters);
        riser = props->addPlatform();
        riser->setName("Riser");
        riser->setOriginX(2.0f);
        riser->setOriginY(2.0f);
        riser->setWidth(2.438f);
        riser->setDepth(1.219f);
        riser->setHeight(0.396f);

        light = new Fixture(&doc);
        QLCFixtureDef *def = uplightDef(&doc);
        light->setFixtureDefinition(def, def->modes().first());
        light->setName("Uplight");
        light->setUniverse(0);
        light->setAddress(0);
        doc.addFixture(light);
        // Upstage-left on the riser, not its middle: on the light is not on the riser.
        props->setFixturePosition(light->id(), 0, 0, QVector3D(2300.0f, 2200.0f, 0.0f));
        FixtureRigProps rp = props->fixtureRigProps(light->id());
        if (onFace)
        {
            // On the riser's front face, a quarter of the way along (a step bar).
            rp.riserPlatformId = riser->id();
            rp.riserFace = FixtureRigProps::RiserFront;
            rp.riserU = 0.6f;
            rp.riserV = 0.2f;
        }
        else
        {
            rp.deckPlatformId = riser->id();
        }
        props->setFixtureRigProps(light->id(), rp);

        mon = new Monitor(&parent, &doc);
        gv = mon->findChild<MonitorGraphicsView *>();
        gv->resize(1000, 700);
        gv->setGridMetrics(1000.0);
        gv->setGridSize(QSize(10, 7));
        gv->setViewPOV(MonitorGraphicsView::PovTop);
        if (gv->fixtureItemForId(light->id()) == nullptr)
            gv->addFixture(light->id());
        gv->updateTargets();
        g_ppm = QLineF(gv->realPositionToPixels(0.0, 0.0), gv->realPositionToPixels(1000.0, 0.0)).length();
    }
    ~Rig() { delete mon; }

    /* Where the light is drawn: the middle of its icon. */
    QPointF lightDrawnAt() const
    {
        MonitorFixtureItem *mi = gv->fixtureItemForId(light->id());
        return mi->pos() + QPointF(mi->cellSize().width() / 2.0, mi->cellSize().height() / 2.0);
    }
    /* Where the target is drawn. */
    QPointF targetDrawnAt(quint32 tid) const
    {
        TargetItem *ti = gv->m_targetItems.value(tid, nullptr);
        return ti != nullptr ? ti->pos() : QPointF(-1e6, -1e6);
    }
    /* A mark already set to follow the light, drawn. */
    quint32 markOnLight()
    {
        StageTarget *t = doc.monitorProperties()->addStageTarget();
        t->setName("On the uplight");
        t->setPosition(QVector3D(6.0f, 5.0f, 0.0f));
        t->setBinding(QStringLiteral("fixture"), light->id());
        gv->updateTargets();
        return t->id();
    }
    QPointF riserDrawnAt() const
    {
        return gv->realPositionToPixels((riser->originX() + riser->width() * 0.5) * 1000.0,
                                        (riser->originY() + riser->depth() * 0.5) * 1000.0);
    }
    /* Drag the light on the plot by @p dx, @p dy metres and let go. */
    void dragLight(qreal dx, qreal dy)
    {
        MonitorFixtureItem *mi = gv->fixtureItemForId(light->id());
        gv->captureMoveUndo();                  // as the press does: one undo step
        mi->setPos(mi->pos() + QPointF(dx, dy) * g_ppm);
        gv->slotFixtureMoved(mi);
        QApplication::processEvents();
    }
};

QComboBox *comboWith(QWidget *dlg, const QString &textPrefix)
{
    for (QComboBox *cb : dlg->findChildren<QComboBox *>())
        for (int i = 0; i < cb->count(); ++i)
            if (cb->itemText(i).startsWith(textPrefix))
                return cb;
    return nullptr;
}

bool pick(QComboBox *cb, const QString &textPrefix)
{
    if (cb == nullptr || !cb->isEnabled())
        return false;
    for (int i = 0; i < cb->count(); ++i)
        if (cb->itemText(i).startsWith(textPrefix))
        {
            cb->setCurrentIndex(i);
            return true;
        }
    return false;
}

/* The Edit Target dialog, when it opens: @p fill sets it, then OK. Closed
   before anything is checked, so a wrong lookup fails the test, not hangs it. */
void driveEditTarget(const std::function<bool(QWidget *)> &fill)
{
    QTimer::singleShot(0, [fill]() {
        QWidget *dlg = QApplication::activeModalWidget();
        const bool filled = dlg != nullptr && fill(dlg);
        QDialogButtonBox *bb = dlg != nullptr ? dlg->findChild<QDialogButtonBox *>() : nullptr;
        QPushButton *ok = bb != nullptr ? bb->button(QDialogButtonBox::Ok) : nullptr;
        if (ok != nullptr)
            ok->click();
        else if (dlg != nullptr)
            dlg->close();
        QVERIFY2(filled && ok != nullptr, "the Edit Target dialog was not as expected");
    });
}

QString at(const QPointF &p)
{
    return QString("(%1, %2)").arg(p.x(), 0, 'f', 1).arg(p.y(), 0, 'f', 1);
}

/* Within 5 cm on the plot: drawn on the same spot. */
bool close(const QPointF &a, const QPointF &b)
{
    return QLineF(a, b).length() < 0.05 * g_ppm;
}

quint32 newestTarget(MonitorProperties *props, int before)
{
    if (props->stageTargets().size() != before + 1)
        return StageTarget::invalidId();
    quint32 id = StageTarget::invalidId();
    for (StageTarget *t : props->stageTargets())
        if (id == StageTarget::invalidId() || t->id() > id)
            id = t->id();
    return id;
}

} // namespace

void TargetFollowsLight_Test::targetHereOnARiserThenFollowsALight()
{
    Rig rig;
    MonitorProperties *props = rig.doc.monitorProperties();
    QVERIFY(rig.gv->m_cellPixels > 0 && g_ppm > 1.0);
    QVERIFY(FloorFollow::isFloorLight(&rig.doc, rig.light->id()));
    QVERIFY(!close(rig.lightDrawnAt(), rig.riserDrawnAt()));

    // Right-click on the riser > Target Here: its dialog opens.
    QPointF live(-1e6, -1e6);
    QPointF onRiser(-1e6, -1e6);
    quint32 tid = StageTarget::invalidId();
    driveEditTarget([&](QWidget *dlg) {
        for (StageTarget *t : props->stageTargets())
            tid = t->id();
        QComboBox *kind = comboWith(dlg, QStringLiteral("None"));
        QComboBox *follows = comboWith(dlg, QStringLiteral("(not bound)"));
        if (!pick(kind, QStringLiteral("Bound to a structure")))
            return false;
        if (!pick(follows, QStringLiteral("Platform — Riser")))
            return false;
        onRiser = rig.targetDrawnAt(tid);
        if (!pick(follows, QStringLiteral("Light — Uplight")))
            return false;
        live = rig.targetDrawnAt(tid);
        return true;
    });
    const int before = props->stageTargets().size();
    emit rig.gv->addItemRequested(QStringLiteral("target"), rig.riserDrawnAt());
    QCOMPARE(newestTarget(props, before), tid);
    StageTarget *t = props->stageTarget(tid);
    QVERIFY(t != nullptr);
    QCOMPARE(t->boundType(), QString("fixture"));
    QCOMPARE(t->boundId(), rig.light->id());

    // Following the riser it stood on the riser; following the light, on the light.
    QVERIFY2(close(onRiser, rig.riserDrawnAt()), qPrintable(at(onRiser) + " vs riser " + at(rig.riserDrawnAt())));
    QVERIFY2(close(live, rig.lightDrawnAt()),
             qPrintable("while editing: target " + at(live) + ", light " + at(rig.lightDrawnAt())));
    QVERIFY2(close(rig.targetDrawnAt(tid), rig.lightDrawnAt()),
             qPrintable("target " + at(rig.targetDrawnAt(tid)) + ", light " + at(rig.lightDrawnAt())));

    // The light moved on the plot: the target goes with it.
    const QPointF was = rig.lightDrawnAt();
    rig.dragLight(-0.6, 0.4);
    QVERIFY(!close(rig.lightDrawnAt(), was));
    QVERIFY2(close(rig.targetDrawnAt(tid), rig.lightDrawnAt()),
             qPrintable("after the move: target " + at(rig.targetDrawnAt(tid)) + ", light " + at(rig.lightDrawnAt())));
}

void TargetFollowsLight_Test::aMarkFollowsTheRiserThenALight()
{
    Rig rig;
    MonitorProperties *props = rig.doc.monitorProperties();

    // Target Here on the riser, Subject left at None: Follows the riser, then the light.
    QPointF onRiser(-1e6, -1e6), onLight(-1e6, -1e6);
    quint32 tid = StageTarget::invalidId();
    driveEditTarget([&](QWidget *dlg) {
        for (StageTarget *t : props->stageTargets())
            tid = t->id();
        QComboBox *follows = comboWith(dlg, QStringLiteral("(not bound)"));
        if (!pick(follows, QStringLiteral("Platform — Riser")))
            return false;
        onRiser = rig.targetDrawnAt(tid);
        if (!pick(follows, QStringLiteral("Light — Uplight")))
            return false;
        onLight = rig.targetDrawnAt(tid);
        return true;
    });
    // Off the riser's middle, so following it is a move.
    const QPointF click = rig.gv->realPositionToPixels(4000.0, 2300.0);
    const int before = props->stageTargets().size();
    emit rig.gv->addItemRequested(QStringLiteral("target"), click);
    QCOMPARE(newestTarget(props, before), tid);
    QVERIFY(!close(click, rig.riserDrawnAt()));
    QVERIFY2(close(onRiser, rig.riserDrawnAt()),
             qPrintable("following the riser: target " + at(onRiser) + ", riser " + at(rig.riserDrawnAt())));
    QVERIFY2(close(onLight, rig.lightDrawnAt()),
             qPrintable("following the light: target " + at(onLight) + ", light " + at(rig.lightDrawnAt())));
    QVERIFY2(close(rig.targetDrawnAt(tid), rig.lightDrawnAt()),
             qPrintable("target " + at(rig.targetDrawnAt(tid)) + ", light " + at(rig.lightDrawnAt())));
}

void TargetFollowsLight_Test::aTargetOnARiserFollowsALightOnItsFace()
{
    Rig rig(true);
    MonitorProperties *props = rig.doc.monitorProperties();
    QVERIFY(FloorFollow::isFloorLight(&rig.doc, rig.light->id()));

    QPointF live(-1e6, -1e6), onRiser(-1e6, -1e6);
    quint32 tid = StageTarget::invalidId();
    driveEditTarget([&](QWidget *dlg) {
        for (StageTarget *t : props->stageTargets())
            tid = t->id();
        // Subject left at None, as a mark on the deck.
        QComboBox *follows = comboWith(dlg, QStringLiteral("(not bound)"));
        if (!pick(follows, QStringLiteral("Platform — Riser")))
            return false;
        onRiser = rig.targetDrawnAt(tid);
        if (!pick(follows, QStringLiteral("Light — Uplight")))
            return false;
        live = rig.targetDrawnAt(tid);
        return true;
    });
    const int before = props->stageTargets().size();
    emit rig.gv->addItemRequested(QStringLiteral("target"), rig.gv->realPositionToPixels(4000.0, 2300.0));
    QCOMPARE(newestTarget(props, before), tid);
    QVERIFY2(close(onRiser, rig.riserDrawnAt()),
             qPrintable("following the riser: target " + at(onRiser) + ", riser " + at(rig.riserDrawnAt())));
    QVERIFY2(close(live, rig.lightDrawnAt()),
             qPrintable("while editing: target " + at(live) + ", light " + at(rig.lightDrawnAt())));
    QVERIFY2(close(rig.targetDrawnAt(tid), rig.lightDrawnAt()),
             qPrintable("target " + at(rig.targetDrawnAt(tid)) + ", light " + at(rig.lightDrawnAt())));
}

void TargetFollowsLight_Test::aNewMarkFollowsALight()
{
    Rig rig;
    MonitorProperties *props = rig.doc.monitorProperties();

    // Add > Add Target Position, Subject None, Follows the light.
    QPointF live(-1e6, -1e6);
    quint32 tid = StageTarget::invalidId();
    driveEditTarget([&](QWidget *dlg) {
        for (StageTarget *t : props->stageTargets())
            tid = t->id();
        QComboBox *kind = comboWith(dlg, QStringLiteral("None"));
        QComboBox *follows = comboWith(dlg, QStringLiteral("(not bound)"));
        if (kind == nullptr || kind->currentText().startsWith(QStringLiteral("None")) == false)
            return false;
        if (!pick(follows, QStringLiteral("Light — Uplight")))
            return false;
        live = rig.targetDrawnAt(tid);
        return true;
    });
    const int before = props->stageTargets().size();
    rig.mon->m_pendingAddScenePos = rig.gv->realPositionToPixels(6000.0, 5000.0);
    rig.mon->slotAddTarget();
    QCOMPARE(newestTarget(props, before), tid);
    QVERIFY2(close(live, rig.lightDrawnAt()),
             qPrintable("while editing: target " + at(live) + ", light " + at(rig.lightDrawnAt())));
    QVERIFY2(close(rig.targetDrawnAt(tid), rig.lightDrawnAt()),
             qPrintable("target " + at(rig.targetDrawnAt(tid)) + ", light " + at(rig.lightDrawnAt())));

    rig.dragLight(0.8, -0.3);
    QVERIFY2(close(rig.targetDrawnAt(tid), rig.lightDrawnAt()),
             qPrintable("after the move: target " + at(rig.targetDrawnAt(tid)) + ", light " + at(rig.lightDrawnAt())));
}

/* The redraw comes from MonitorProperties::fixturePositionChanged() and
   rigPropsChanged(), whatever moved the light: each way here. */
#define ON_LIGHT(rig, tid, when) \
    QVERIFY2(close((rig).targetDrawnAt(tid), (rig).lightDrawnAt()), \
             qPrintable(QString(when) + ": target " + at((rig).targetDrawnAt(tid)) \
                        + ", light " + at((rig).lightDrawnAt())))

void TargetFollowsLight_Test::undoAndRestoreRigOfALightMove()
{
    Rig rig;
    const quint32 tid = rig.markOnLight();
    ON_LIGHT(rig, tid, "at first");
    const QPointF first = rig.lightDrawnAt();
    const QByteArray before = rig.mon->rigSnapshot();

    // Dragged, then Undo: the light goes back and the target with it.
    rig.dragLight(-0.6, 0.4);
    QVERIFY(!close(rig.lightDrawnAt(), first));
    ON_LIGHT(rig, tid, "dragged");
    rig.mon->undo();
    QApplication::processEvents();
    QVERIFY2(close(rig.lightDrawnAt(), first), qPrintable("light after undo " + at(rig.lightDrawnAt())));
    ON_LIGHT(rig, tid, "after undo");

    // Dragged again, then the rig as it was (an edit dialog's Cancel, a rig
    // undo step). The plot is rebuilt, at the show's own scale: compared in
    // metres and on the new plot.
    const QVector3D stored = rig.doc.monitorProperties()->fixturePosition(rig.light->id(), 0, 0);
    rig.dragLight(0.7, -0.2);
    ON_LIGHT(rig, tid, "dragged again");
    rig.mon->restoreRig(before);
    QApplication::processEvents();
    g_ppm = QLineF(rig.gv->realPositionToPixels(0.0, 0.0), rig.gv->realPositionToPixels(1000.0, 0.0)).length();
    QVERIFY((rig.doc.monitorProperties()->fixturePosition(rig.light->id(), 0, 0) - stored).length() < 1.0f);
    ON_LIGHT(rig, tid, "after restoreRig");
}

void TargetFollowsLight_Test::theRiserCarriesItsLightAndTheTarget()
{
    Rig rig;
    const quint32 tid = rig.markOnLight();
    ON_LIGHT(rig, tid, "at first");
    const QPointF first = rig.lightDrawnAt();

    // The riser the uplight stands on, dragged on the plot: it rides along.
    PlatformItem *pi = rig.gv->m_platformItems.value(rig.riser->id(), nullptr);
    QVERIFY(pi != nullptr);
    pi->setPos(pi->pos() + QPointF(1.0, 0.5) * g_ppm);
    rig.gv->slotPlatformMoved(pi);
    QApplication::processEvents();
    QVERIFY2(!close(rig.lightDrawnAt(), first), qPrintable("the light did not ride the riser " + at(rig.lightDrawnAt())));
    ON_LIGHT(rig, tid, "riser moved");

}

void TargetFollowsLight_Test::undoOfARiserMove()
{
    Rig rig;
    const quint32 tid = rig.markOnLight();
    const QPointF first = rig.lightDrawnAt();
    PlatformItem *pi = rig.gv->m_platformItems.value(rig.riser->id(), nullptr);
    QVERIFY(pi != nullptr);
    pi->setPos(pi->pos() + QPointF(1.0, 0.5) * g_ppm);
    rig.gv->slotPlatformMoved(pi);
    QApplication::processEvents();
    rig.gv->updateTargets();                    // drawn where the riser took it
    ON_LIGHT(rig, tid, "riser moved");

    // Undo puts the riser and its light back: the target goes back with them.
    rig.mon->undo();
    QApplication::processEvents();
    QVERIFY2(close(rig.lightDrawnAt(), first), qPrintable("light after undo " + at(rig.lightDrawnAt())));
    ON_LIGHT(rig, tid, "riser move undone");
}

void TargetFollowsLight_Test::aLightOnTheRisersFaceRidesItAndTheTarget()
{
    Rig rig(true);
    const quint32 tid = rig.markOnLight();
    ON_LIGHT(rig, tid, "at first");
    const QPointF first = rig.lightDrawnAt();

    // The riser dragged: the bar on its face goes with it, and the target too.
    PlatformItem *pi = rig.gv->m_platformItems.value(rig.riser->id(), nullptr);
    QVERIFY(pi != nullptr);
    pi->setPos(pi->pos() + QPointF(1.0, 0.5) * g_ppm);
    rig.gv->slotPlatformMoved(pi);
    QApplication::processEvents();
    QVERIFY2(!close(rig.lightDrawnAt(), first), qPrintable("the bar did not ride the riser " + at(rig.lightDrawnAt())));
    ON_LIGHT(rig, tid, "riser moved");

    // Undone: the riser, the bar and the target go back.
    rig.mon->undo();
    QApplication::processEvents();
    QVERIFY2(close(rig.lightDrawnAt(), first), qPrintable("bar after undo " + at(rig.lightDrawnAt())));
    ON_LIGHT(rig, tid, "riser move undone");
}

void TargetFollowsLight_Test::fixturePropertiesMovesTheLightAndTheTarget()
{
    Rig rig;
    const quint32 tid = rig.markOnLight();
    const QPointF first = rig.lightDrawnAt();

    // Fixture Properties: X and Y typed in, the target follows live and after OK.
    QPointF liveTarget(-1e6, -1e6), liveLight(-1e6, -1e6);
    bool typed = false;
    QTimer::singleShot(0, [&]() {
        QWidget *dlg = nullptr;
        for (QWidget *w : QApplication::topLevelWidgets())
            if (w->isVisible() && qobject_cast<QDialog *>(w) != nullptr
                && w->windowTitle().startsWith(QStringLiteral("Fixture Properties")))
                dlg = w;
        QDoubleSpinBox *x = dlg != nullptr ? dlg->findChild<QDoubleSpinBox *>("fixtureX") : nullptr;
        QDoubleSpinBox *y = dlg != nullptr ? dlg->findChild<QDoubleSpinBox *>("fixtureY") : nullptr;
        if (x != nullptr && y != nullptr && x->isEnabled() && y->isEnabled())
        {
            x->setValue(x->value() + 1.5);
            y->setValue(y->value() + 1.0);
            QApplication::processEvents();
            liveTarget = rig.targetDrawnAt(tid);
            liveLight = rig.lightDrawnAt();
            typed = true;
        }
        QDialogButtonBox *bb = dlg != nullptr ? dlg->findChild<QDialogButtonBox *>() : nullptr;
        QPushButton *ok = bb != nullptr ? bb->button(QDialogButtonBox::Ok) : nullptr;
        if (ok != nullptr)
            ok->click();
        else if (dlg != nullptr)
            dlg->close();
    });
    rig.mon->editFixtureProperties(rig.light->id());
    QApplication::processEvents();
    QVERIFY2(typed, "Fixture Properties' X and Y were not found");
    QVERIFY2(!close(liveLight, first), qPrintable("the light did not move " + at(liveLight)));
    QVERIFY2(close(liveTarget, liveLight),
             qPrintable("while editing: target " + at(liveTarget) + ", light " + at(liveLight)));
    QVERIFY(!close(rig.lightDrawnAt(), first));
    ON_LIGHT(rig, tid, "after OK");
}

QTEST_MAIN(TargetFollowsLight_Test)
