/*
  Q Light Controller Plus
  shadowview_test.cpp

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

#include <QApplication>
#include <QImage>
#include <QtTest>
#include <QDir>
#include <cmath>

#include "../../../engine/test/common/stdprelude.h"
#define protected public
#define private public
#include "structurestudioview.h"
#include "monitorgraphicsview.h"
#undef private
#undef protected

#include "../../../engine/test/common/steppedshow.h"
#include "shadowview_test.h"
#include "monitorproperties.h"
#include "qlcfixturedefcache.h"
#include "qlcfixturemode.h"
#include "qlcfixturedef.h"
#include "figureshadow.h"
#include "qlcphysical.h"
#include "stageplatform.h"
#include "stagetarget.h"
#include "effectruns.h"
#include "qlcpalette.h"
#include "qlcchannel.h"
#include "shadowcast.h"
#include "scenery.h"
#include "fixture.h"
#include "scene.h"
#include "doc.h"

/* A deck 12 m wide and 8 m deep, a white cyc 7 m high at the back of it,
   three pars on the deck 6 m downstage pointing up it, and Ada halfway. */

namespace
{
const float kMid = 7.0f, kBack = 1.0f, kFront = 7.0f;

Fixture *par(Doc *doc, const QString &name, float x, quint32 address)
{
    QLCFixtureDef *def = doc->fixtureDefCache()->fixtureDef("Test", "Floor Par");
    if (def == nullptr)
    {
        def = new QLCFixtureDef;
        def->setManufacturer("Test");
        def->setModel("Floor Par");
        def->setType(QLCFixtureDef::ColorChanger);
        QLCFixtureMode *mode = new QLCFixtureMode(def);
        mode->setName("4 Channel");
        const QList<QPair<QString, QLCChannel::PrimaryColour>> chans = {
            { "Dimmer", QLCChannel::NoColour }, { "Red", QLCChannel::Red }, { "Green", QLCChannel::Green },
            { "Blue", QLCChannel::Blue } };
        for (int i = 0; i < chans.size(); ++i)
        {
            QLCChannel *ch = new QLCChannel;
            ch->setName(chans.at(i).first);
            ch->setGroup(QLCChannel::Intensity);
            ch->setColour(chans.at(i).second);
            def->addChannel(ch);
            mode->insertChannel(ch, quint32(i));
        }
        QLCPhysical ph;
        ph.setWidth(200);
        ph.setHeight(200);
        ph.setDepth(200);
        ph.setLensDegreesMin(70);
        ph.setLensDegreesMax(70);
        mode->setPhysical(ph);
        def->addMode(mode);
        doc->fixtureDefCache()->addFixtureDef(def);
    }
    Fixture *f = new Fixture(doc);
    f->setName(name);
    f->setFixtureDefinition(def, def->modes().first());
    f->setUniverse(0);
    f->setAddress(address);
    if (!doc->addFixture(f))
        return nullptr;
    MonitorProperties *mp = doc->monitorProperties();
    mp->setFixturePosition(f->id(), 0, 0, QVector3D(x * 1000 - 100, kFront * 1000 - 100, 0.2f));
    FixtureRigProps rp = mp->fixtureRigProps(f->id());
    rp.fixedAim = true;
    rp.panZeroDir = 180.0f;
    rp.aimDown = -25.0f;
    mp->setFixtureRigProps(f->id(), rp);
    return f;
}

QLCPalette *look(Doc *doc, QLCPalette::PaletteType type, const QVariant &value)
{
    QLCPalette *p = new QLCPalette(type, doc);
    p->setValue(value);
    doc->addPalette(p);
    return p;
}

/* The stage, with a layer of @p lights in @p colour on it, played: with a
   Shadow @p height cm high of Ada at @p stands, or (0) with none. */
struct Stage
{
    Doc *doc;
    QList<Fixture *> pars;
    StageTarget *ada = nullptr;
    Scene *cue = nullptr;
    std::unique_ptr<SteppedShow> show;

    Stage(Doc *d, int lights, const QColor &colour, int height, int what = ShadowCast::OneGiant,
          const QVector2D &stands = QVector2D(kMid, 4))
        : doc(d)
    {
        MonitorProperties *mp = doc->monitorProperties();
        StagePlatform *deck = mp->addPlatform();
        deck->setName("Deck");
        deck->setOriginX(kMid - 6.0f);
        deck->setOriginY(kBack - 0.5f);
        deck->setWidth(12.0f);
        deck->setDepth(8.0f);
        deck->setHeight(0.0f);
        Scenery *cyc = mp->addScenery();
        cyc->setKind(Scenery::Cyclorama);
        cyc->setName("Cyc");
        cyc->setOriginX(kMid);
        cyc->setOriginY(kBack);
        cyc->setWidth(12.0f);
        cyc->setHeight(7.0f);
        ada = mp->addStageTarget();
        ada->setName("Ada");
        ada->setKind(StageTarget::Kind::Person);
        ada->setPersonHeight(1.75f);
        ada->setX(stands.x());
        ada->setY(stands.y());
        cue = new Scene(doc);
        cue->setName("Cue");
        doc->addFunction(cue);
        for (int i = 0; i < lights; ++i)
        {
            pars << par(doc, QString("Par %1").arg(i + 1), kMid + 0.8f * (float(i) - float(lights - 1) / 2.0f), quint32(i * 4));
            cue->addFixture(pars.last()->id());
        }
        cue->addPalette(look(doc, QLCPalette::Color, colour)->id());
        cue->addPalette(look(doc, QLCPalette::Dimmer, 255)->id());
        QLCPalette *aim = new QLCPalette(QLCPalette::Aim, doc);
        aim->setStageTargetId(ada->id());
        doc->addPalette(aim);
        cue->addPalette(aim->id());
        if (height > 0)
        {
            QLCPalette *fx = new QLCPalette(QLCPalette::Effect, doc);
            fx->setName("Shadow");
            fx->setScriptPath(QString(QLC_TEST_RESOURCE_ROOT) + "effectscripts/shadow.js");
            fx->setEffectParamValue(EffectRuns::runsKey(), 0);
            fx->setEffectParamValue(ShadowCast::heightKey(), height);
            fx->setEffectParamValue(ShadowCast::whatKey(), what);
            doc->addPalette(fx);
            cue->addPalette(fx->id());
        }
        show.reset(new SteppedShow(doc));
        cue->start(doc->masterTimer(), FunctionParent::master());
        settle();
    }

    ~Stage()
    {
        cue->stop(FunctionParent::master());
        show->step(3);
    }

    /* The engine a few ticks on, and what goes out onto the fixtures. */
    void settle()
    {
        show->step(6);
        const QList<Universe *> unis = doc->inputOutputMap()->claimUniverses();
        const QByteArray out = *unis.first()->postGMValues();
        doc->inputOutputMap()->releaseUniverses(false);
        for (Fixture *f : std::as_const(pars))
            f->setChannelValues(out);
    }

    /* The plan being played. */
    ShadowCast::Plan plan() const
    {
        const QList<EffectInstance::Shadow> all = doc->effectScriptRunner()->shadows();
        return all.isEmpty() ? ShadowCast::Plan() : all.first().plan;
    }

    void stand(const QVector3D &at)
    {
        ada->setPosition(at);
        doc->monitorProperties()->notifyStageTargetsChanged();
        settle();
    }
};

/* The rig from the house, in the dark, over the person's shoulder. */
struct View
{
    StructureStudioView v;
    QImage img;
    explicit View(Doc *doc, double azimuth = 0.0, double elevation = 8.0, double room = 0.0)
        : v(doc, StructureStudioView::StageKind, 0)
    {
        v.resize(1000, 700);
        v.setPlane(StructureStudioView::Angled);
        v.setAngledView(azimuth, elevation);
        v.setLiveValues(true);
        v.setDecorations(false);
        v.setAmbient(room);
        v.setBeams(true);
        take();
    }
    void take() { img = v.grab().toImage().convertToFormat(QImage::Format_RGB32); }
    /* The colour @p q shows in: the middle of a few pixels. */
    QColor at(const QVector3D &q) const
    {
        const QPointF c = v.w2s(q) * img.devicePixelRatio();
        int r = 0, g = 0, b = 0, n = 0;
        for (int dx = -1; dx <= 1; ++dx)
            for (int dy = -1; dy <= 1; ++dy)
            {
                const QPoint px(qRound(c.x()) + dx, qRound(c.y()) + dy);
                if (!img.rect().contains(px))
                    continue;
                const QColor k = img.pixelColor(px);
                r += k.red();
                g += k.green();
                b += k.blue();
                ++n;
            }
        return n == 0 ? QColor() : QColor(r / n, g / n, b / n);
    }
};

int bright(const QColor &c)
{
    return c.red() + c.green() + c.blue();
}

QString say(const QColor &c)
{
    return QString("(%1, %2, %3)").arg(c.red()).arg(c.green()).arg(c.blue());
}

void shot(const QImage &img, const QString &name)
{
    const QString dir = qEnvironmentVariable("QLC_SHOT_DIR");
    if (!dir.isEmpty() && QDir().mkpath(dir))
        QVERIFY(img.save(QDir(dir).filePath(name + ".png")));
}

double area(const QVector3D &a, const QVector3D &b, const QVector3D &c)
{
    return 0.5 * double(QVector3D::crossProduct(b - a, c - a).length());
}
}

void ShadowView_Test::init()
{
    m_doc = new Doc(this);
}

void ShadowView_Test::cleanup()
{
    delete m_doc;
    m_doc = nullptr;
}

void ShadowView_Test::whatIsLeftIsTheLitRest()
{
    // A light at the origin, somebody 2 m off, a wall at 6 m.
    const QVector3D light(0, 0, 1);
    QVector<FigureShadow::Part> parts;
    FigureShadow::add(light, QVector3D(0, 1, 0), qDegreesToRadians(40.0),
                      { QVector3D(0, 2, 0), 1.75f, QVector2D(0, -1) }, parts);
    QVERIFY(!parts.isEmpty());
    const FigureShadow::Corner a { QVector3D(-4, 6, -2), 1.0 }, b { QVector3D(4, 6, -2), 0.5 },
                               c { QVector3D(0, 6, 8), 0.0 };
    const QVector<FigureShadow::Piece> left = FigureShadow::cut(a, b, c, light, parts);
    double lit = 0.0;
    for (const FigureShadow::Piece &p : left)
        for (int i = 1; i + 1 < p.size(); ++i)
            lit += area(p[0].q, p[i].q, p[i + 1].q);
    const double whole = area(a.q, b.q, c.q);

    // The shadow, measured point by point.
    auto shaded = [&](const QVector3D &q) {
        return std::any_of(parts.cbegin(), parts.cend(), [&](const FigureShadow::Part &p) {
            return std::all_of(p.sides.cbegin(), p.sides.cend(), [&](const QVector3D &n) {
                return QVector3D::dotProduct(q - light, n) > 0.0f; }); });
    };
    const int n = 200;
    int in = 0, all = 0;
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n - i; ++j)
        {
            const float u = (float(i) + 0.33f) / float(n), v = (float(j) + 0.33f) / float(n);
            in += shaded(a.q + (b.q - a.q) * u + (c.q - a.q) * v);
            ++all;
        }
    const double shade = whole * in / all;
    QVERIFY2(shade > 0.5, qPrintable(QString::number(shade)));
    QVERIFY2(std::fabs(whole - shade - lit) < 0.02 * whole,
             qPrintable(QString("%1 lit of %2, the shadow %3").arg(lit).arg(whole).arg(shade)));
    for (const FigureShadow::Piece &p : left)
    {
        QVector3D mid;
        for (const FigureShadow::Corner &k : p)
            mid += k.q / float(p.size());
        double size = 0.0;
        for (int i = 1; i + 1 < p.size(); ++i)
            size += area(p[0].q, p[i].q, p[i + 1].q);
        // (a sliver along the edge of it is on either side)
        QVERIFY2(size < 1e-4 || !shaded(mid), qPrintable(QString("a lit piece of %1 in the shadow").arg(size)));
        // How lit it is, as the whole triangle had it there.
        for (const FigureShadow::Corner &k : p)
        {
            const double v = (double(k.q.z()) + 2.0) / 10.0;
            const double u = (double(k.q.x()) + 4.0) / 8.0 - v / 2.0;
            QVERIFY(std::fabs(k.a - (1.0 - v - u + 0.5 * u)) < 1e-4);
        }
    }
    // A wall in front of them has none of it.
    const FigureShadow::Corner x { QVector3D(-1, 1, 0), 1.0 }, y { QVector3D(1, 1, 0), 1.0 }, z { QVector3D(0, 1, 2), 1.0 };
    QCOMPARE(FigureShadow::cut(x, y, z, light, parts).size(), 1);
}

void ShadowView_Test::theShadowIsAsTallAsAsked()
{
    Stage s(m_doc, 1, QColor(255, 255, 255), 450);
    QVERIFY(s.plan().there());
    s.stand(s.plan().mark);
    View view(m_doc);
    shot(view.img, "one-giant");
    // Up the cyc through the middle of the shadow: dark, then lit.
    const float x = s.plan().shadow.at.x();
    const QColor beside = view.at(QVector3D(x + 2.2f, kBack, 4.0f));
    QVERIFY2(bright(beside) > 90, qPrintable("the cyc isn't lit: " + say(beside)));
    // (beside the line down the middle of it; what is left there is the air and the room)
    auto dark = [&](float z) { return bright(view.at(QVector3D(x + 0.12f, kBack, z))) < bright(beside) * 3 / 4; };
    float top = 0.0f;
    for (float z = 6.0f; z > 1.0f && top == 0.0f; z -= 0.02f)
        if (dark(z) && dark(z - 0.15f))
            top = z;
    QVERIFY2(std::fabs(top - 4.5f) < 0.12f, qPrintable(QString("the shadow is %1 m, not 4.5").arg(double(top))));
    // Two steps nearer to the light it is taller, as it is on stage.
    s.stand(s.plan().mark + QVector3D(0, 0.4f, 0));
    view.take();
    QVERIFY(dark(4.75f));
}

void ShadowView_Test::threeLightsThrowThreeColours()
{
    Stage s(m_doc, 3, QColor(255, 255, 255), 400, ShadowCast::InColor);
    QCOMPARE(s.plan().lights.size(), 3);
    s.stand(s.plan().mark);
    View view(m_doc);
    shot(view.img, "in-colour");
    // Each head, where that light alone would have it.
    const ShadowCast cast(m_doc);
    for (const ShadowCast::Light &l : s.plan().lights)
    {
        const ShadowCast::Landing on = cast.landing(l.fixture, s.plan().mark, 1.75f);
        QVERIFY(on.lands);
        const QColor c = view.at(on.at - QVector3D(0.12f, 0, 0.25f));
        const int own = l.part == ShadowCast::Red ? c.red() : l.part == ShadowCast::Green ? c.green() : c.blue();
        const int rest = (c.red() + c.green() + c.blue() - own) / 2;
        QVERIFY2(rest > 60 && own < rest * 3 / 4,
                 qPrintable(QString("the shadow from the light with part %1 is %2").arg(l.part).arg(say(c))));
    }
}

void ShadowView_Test::noShadowWithoutTheEffect()
{
    Stage s(m_doc, 1, QColor(255, 255, 255), 0, ShadowCast::OneGiant);
    QVERIFY(m_doc->effectScriptRunner()->shadows().isEmpty());
    View view(m_doc);
    const QColor behind = view.at(QVector3D(kMid, kBack, 2.9f)),
                 beside = view.at(QVector3D(kMid + 1.6f, kBack, 2.9f));
    QVERIFY2(bright(beside) > 90 && bright(behind) > bright(beside) * 3 / 4, qPrintable(say(behind) + " " + say(beside)));
    QVERIFY(view.v.m_shadowBodies.isEmpty());
    shot(view.img, "without");
}

void ShadowView_Test::theMarkIsThereInDesign()
{
    Stage s(m_doc, 1, QColor(255, 255, 255), 450);
    View view(m_doc, 30.0, 30.0, 0.5);
    auto marks = [&view]() {
        int amber = 0;
        for (int y = 0; y < view.img.height(); ++y)
            for (int x = 0; x < view.img.width(); ++x)
            {
                const QColor c = view.img.pixelColor(x, y);
                amber += c.red() > 90 && c.green() > 60 && c.blue() < c.green() / 3;
            }
        return amber;
    };
    const int design = marks();
    shot(view.img, "mark");
    s.show->ticking([this]() { m_doc->setMode(Doc::Operate); });
    s.settle();
    view.take();
    // (the ring round her feet is there in both)
    QVERIFY2(design > marks() + 100, qPrintable(QString("%1 in Design, %2 in Operate").arg(design).arg(marks())));
    s.show->ticking([this]() { m_doc->setMode(Doc::Design); });
}

void ShadowView_Test::thePlotHasTheMark()
{
    Stage s(m_doc, 1, QColor(255, 255, 255), 450);
    MonitorGraphicsView plot(m_doc);
    plot.resize(900, 700);
    plot.setGridMetrics(1000.0);
    plot.setGridSize(QSize(14, 10));
    for (Fixture *f : std::as_const(s.pars))
        plot.addFixture(f->id(), QPointF(m_doc->monitorProperties()->fixturePosition(f->id(), 0, 0).x(),
                                         m_doc->monitorProperties()->fixturePosition(f->id(), 0, 0).y()));
    plot.updatePlatforms();
    plot.updateTargets();
    plot.show();
    QVERIFY(QTest::qWaitForWindowExposed(&plot));
    QCoreApplication::processEvents();
    auto crossAt = [&]() {
        const QImage img = plot.viewport()->grab().toImage();
        const QVector3D m = s.plan().mark * 1000.0f;
        const QPointF c = plot.viewportTransform().map(plot.projectMm(double(m.x()), double(m.y()), double(m.z())))
                          * img.devicePixelRatio();
        shot(img, "plot");
        int amber = 0;
        for (int dx = -4; dx <= 4; ++dx)
            for (int dy = -4; dy <= 4; ++dy)
                if (img.rect().contains(qRound(c.x()) + dx, qRound(c.y()) + dy))
                {
                    const QColor k = img.pixelColor(qRound(c.x()) + dx, qRound(c.y()) + dy);
                    amber += k.red() > 150 && k.green() > 100 && k.blue() < 80;
                }
        return amber;
    };
    QVERIFY2(crossAt() > 5, qPrintable(QString::number(crossAt())));
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("qlcconsole-test"));
    ShadowView_Test test;
    return QTest::qExec(&test, argc, argv);
}
