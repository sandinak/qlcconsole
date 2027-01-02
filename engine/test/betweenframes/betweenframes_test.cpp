/*
  Q Light Controller Plus - Unit test
  betweenframes_test.cpp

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

#include <QElapsedTimer>
#include <QSemaphore>
#include <QtTest>
#include <atomic>
#include <functional>

#include "betweenframes_test.h"
#include "monitorproperties.h"
#include "inputoutputmap.h"
#include "stageplatform.h"
#include "betweenframes.h"
#include "fixturegroup.h"
#include "showfunction.h"
#include "stagetarget.h"
#include "mastertimer.h"
#include "qlcpalette.h"
#include "dmxsource.h"
#include "qlcpoint.h"
#include "fixture.h"
#include "script.h"
#include "track.h"
#include "scene.h"
#include "show.h"
#include "efx.h"
#include "doc.h"

namespace
{
/** A frame that takes its time, once asked to, and looks at the show all
 *  the while. */
class SlowFrame final : public DMXSource
{
public:
    explicit SlowFrame(Doc *doc) : m_doc(doc) {}

    void writeDMX(MasterTimer *, QList<Universe *>) override
    {
        if (!asked.exchange(false))
            return;
        const QList<quintptr> first = seen();
        reading = true;
        begun.release();
        for (int i = 0; i < 80 && !moved; ++i)
        {
            QThread::usleep(500);
            moved = seen() != first;
        }
        reading = false;
    }

    std::atomic<bool> asked { false };
    std::atomic<bool> reading { false };
    std::atomic<bool> moved { false };      //!< the show changed under the frame
    QSemaphore begun;

private:
    QList<quintptr> seen() const
    {
        const MonitorProperties *stage = m_doc->monitorProperties();
        QList<quintptr> out { quintptr(m_doc->fixturesCount()), quintptr(m_doc->functions().size()),
                              quintptr(stage->platforms().size()) };
        for (quint32 id = 0; id < 5; ++id)
            out << quintptr(m_doc->fixture(id)) << quintptr(m_doc->function(id))
                << quintptr(stage->fixturePosition(id, 0, 0).x());
        if (const Fixture *f = m_doc->fixture(1))
            out << quintptr(f->fixtureMode());
        return out;
    }
    Doc *m_doc;
};

/** A small show, playing nothing. */
struct Stage
{
    Stage() : doc(nullptr)
    {
        for (int i = 0; i < 3; ++i)
        {
            Fixture *f = new Fixture(&doc);
            f->setName(QStringLiteral("Light %1").arg(i + 1));
            f->setUniverse(0);
            f->setAddress(quint32(i * 4));
            f->setChannels(4);
            doc.addFixture(f);
            doc.monitorProperties()->setFixturePosition(f->id(), 0, 0, QVector3D(i * 1000.0f, 0, 0));
        }
        group = new FixtureGroup(&doc);
        group->setSize(QSize(4, 4));
        doc.addFixtureGroup(group);
        group->assignFixture(0, QLCPoint(0, 0));
        look = new QLCPalette(QLCPalette::Dimmer);
        look->setValue(100);
        doc.addPalette(look);
        scene = new Scene(&doc);
        doc.addFunction(scene);
        show = new Show(&doc);
        doc.addFunction(show);
        track = new Track();
        show->addTrack(track);
        clip = track->createShowFunction(scene->id());
        script = new Script(&doc);
        doc.addFunction(script);
        riser = doc.monitorProperties()->addPlatform()->id();
        subject = doc.monitorProperties()->addStageTarget()->id();
    }
    Doc doc;
    FixtureGroup *group;
    QLCPalette *look;
    Scene *scene;
    Show *show;
    Track *track;
    ShowFunction *clip;
    Script *script;
    quint32 riser;
    quint32 subject;
};
}

typedef std::function<void(Stage &)> Edit;
Q_DECLARE_METATYPE(Edit)

void BetweenFrames_Test::anEditWaitsForTheFrame_data()
{
    QTest::addColumn<Edit>("edit");
    auto row = [](const char *name, Edit edit) { QTest::newRow(name) << edit; };

    row("a look's value", [](Stage &s) { s.look->setValue(200); });
    row("a look's values", [](Stage &s) { s.look->setValues({ 20, 30 }); });
    row("a look's spread", [](Stage &s) { s.look->setFanningValue(40); });
    row("an effect's setting", [](Stage &s) { s.look->setEffectParamValue(QStringLiteral("speed"), 2); });
    row("a look's source", [](Stage &s) { s.look->setColourSource(QStringLiteral("5600K")); });
    row("a look made", [](Stage &s) { s.doc.addPalette(new QLCPalette(QLCPalette::Color)); });
    row("a look deleted", [](Stage &s) { s.doc.deletePalette(s.look->id()); });

    row("a light in a group", [](Stage &s) { s.group->assignFixture(1, QLCPoint(1, 1)); });
    row("a light out of a group", [](Stage &s) { s.group->resignFixture(0); });
    row("a group's lights swapped", [](Stage &s) { s.group->swap(QLCPoint(0, 0), QLCPoint(2, 2)); });
    row("a group made", [](Stage &s) { s.doc.addFixtureGroup(new FixtureGroup(&s.doc)); });
    row("a group deleted", [](Stage &s) { s.doc.deleteFixtureGroup(s.group->id()); });

    row("a light added", [](Stage &s) {
        Fixture *f = new Fixture(&s.doc);
        f->setAddress(100);
        f->setChannels(2);
        s.doc.addFixture(f);
    });
    row("a light deleted", [](Stage &s) { s.doc.deleteFixture(2); });
    row("a light's mode", [](Stage &s) {
        Fixture *f = s.doc.fixture(1);
        QLCFixtureDef *def = f->genericDimmerDef(3);
        f->setFixtureDefinition(def, f->genericDimmerMode(def, 3));
    });
    row("a function made", [](Stage &s) { s.doc.addFunction(new Scene(&s.doc)); });
    row("a function deleted", [](Stage &s) { s.doc.deleteFunction(s.scene->id()); });
    row("a track in a show", [](Stage &s) { s.show->addTrack(new Track()); });
    row("a track out of a show", [](Stage &s) { s.show->removeTrack(s.show->tracks().first()->id()); });

    row("a clip out of a show", [](Stage &s) { s.track->removeShowFunction(s.clip); });
    row("a script's lines", [](Stage &s) { s.script->setData(QStringLiteral("wait:1s\n")); });
    row("a script's next line", [](Stage &s) { s.script->appendData(QStringLiteral("wait:1s")); });

    row("a light moved on the plot", [](Stage &s) { s.doc.monitorProperties()->setFixturePosition(1, 0, 0, QVector3D(5, 6, 7)); });
    row("a light turned", [](Stage &s) { s.doc.monitorProperties()->setFixtureRotation(1, 0, 0, QVector3D(0, 90, 0)); });
    row("a riser put in", [](Stage &s) { s.doc.monitorProperties()->addPlatform(); });
    row("a riser taken away", [](Stage &s) { s.doc.monitorProperties()->removePlatform(s.riser); });
    row("a target added", [](Stage &s) { s.doc.monitorProperties()->addStageTarget(); });
    row("a target deleted", [](Stage &s) { s.doc.monitorProperties()->removeStageTarget(s.subject); });
    row("the plot, undone", [](Stage &s) {
        MonitorProperties *m = s.doc.monitorProperties();
        m->restoreSnapshot(m->snapshot(&s.doc), &s.doc);
    });
}

void BetweenFrames_Test::anEditWaitsForTheFrame()
{
    QFETCH(Edit, edit);
    Stage stage;
    SlowFrame frame(&stage.doc);
    MasterTimer *timer = stage.doc.masterTimer();
    timer->registerDMXSource(&frame);
    timer->start();

    frame.asked = true;
    QVERIFY(frame.begun.tryAcquire(1, 5000));
    QVERIFY(frame.reading);
    edit(stage);
    const bool still = frame.reading;       // the frame went on under the edit
    QTRY_VERIFY(!frame.reading);
    timer->unregisterDMXSource(&frame);
    timer->stop();
    QVERIFY(!still);
    QVERIFY(!frame.moved);
}

void BetweenFrames_Test::editsNest()
{
    Stage stage;
    InputOutputMap *io = stage.doc.inputOutputMap();
    io->claimUniverses();
    stage.look->setValue(12);
    {
        BetweenFrames hold(&stage.doc);
        BetweenFrames again(&stage.doc);
        again.done();
        again.done();
        stage.group->assignFixture(1, QLCPoint(1, 1));
    }
    io->releaseUniverses(false);
    QCOMPARE(stage.look->intValue1(), 12);

    // All of it let go: another thread can have it.
    bool had = false;
    QThread *other = QThread::create([&] {
        io->claimUniverses();
        had = true;
        io->releaseUniverses(false);
    });
    other->start();
    QVERIFY(other->wait(5000));
    delete other;
    QVERIFY(had);

    // A look of no show, and no show: nothing to wait for.
    QLCPalette loose(QLCPalette::Dimmer);
    loose.setValue(1);
    BetweenFrames none(nullptr);
}

void BetweenFrames_Test::aFaderWhileACueTakesHold()
{
    Stage stage;
    EFX *efx = new EFX(&stage.doc);
    stage.doc.addFunction(efx);
    const int mine = efx->requestAttributeOverride(EFX::Width, 50);
    std::atomic<bool> go { true };
    std::atomic<int> times { 0 };
    QThread *cue = QThread::create([&] {
        while (go)
        {
            QList<int> held;
            for (int i = 0; i < 5; ++i)
                held << efx->requestAttributeOverride(EFX::Width, 100);
            for (int id : std::as_const(held))
                efx->releaseAttributeOverride(id);
            ++times;
        }
    });
    cue->start();
    QElapsedTimer clock;
    clock.start();
    for (int i = 0; clock.elapsed() < 400 || times < 50; ++i)
    {
        efx->adjustAttribute(i % 100, mine);
        if (efx->attributes().isEmpty())
            break;
    }
    go = false;
    QVERIFY(cue->wait(5000));
    delete cue;
    efx->adjustAttribute(25, mine);
    QCOMPARE(efx->getAttributeValue(EFX::Width), 25.0);
    efx->releaseAttributeOverride(mine);
    QCOMPARE(efx->getAttributeValue(EFX::Width), 127.0);
}

QTEST_MAIN(BetweenFrames_Test)
