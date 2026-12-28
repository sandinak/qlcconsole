/*
  Q Light Controller Plus
  precedence_test.cpp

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

#include <thread>
#include <QSettings>
#include <QWidget>
#include <QFile>
#include <QDir>
#include <QtTest>

#include "../../../engine/test/common/stdprelude.h"
#define private public
#define protected public
#include "mastertimer.h"
#include "universe.h"
#ifndef PRECEDENCE_NO_VC
#include "virtualconsole.h"
#include "vcslider.h"
#endif
#include "showtreecontroller.h"
#undef protected
#undef private

#include "precedence_test.h"
#include "iopluginstub.h"
#include "ioplugincache.h"
#include "qlcfile.h"
#include "programmercontroller.h"
#include "simpledeskengine.h"
#include "stagetarget.h"
#include "outputrulekeeper.h"
#include "monitorproperties.h"
#include "showtreemodel.h"
#include "inputoutputmap.h"
#include "functionparent.h"
#include "qlcfixturedef.h"
#include "qlcfixturemode.h"
#include "qlccapability.h"
#include "focussession.h"
#include "groupmasters.h"
#include "fixturegroup.h"
#include "controlmap.h"
#include "layerrides.h"
#include "fixturerest.h"
#include "lastlookeffect.h"
#include "showcontrol.h"
#include "collection.h"
#include "qlcphysical.h"
#include "qlcpalette.h"
#include "qlcchannel.h"
#include "fixture.h"
#include "chaser.h"
#include "scene.h"
#include "doc.h"

using namespace ShowTree;

namespace
{
Target groupTarget(quint32 g)
{
    Target t;
    t.groups << g;
    return t;
}

quint32 palette(Doc *doc, QLCPalette::PaletteType type, const QVariantList &values)
{
    QLCPalette *p = new QLCPalette(type, doc);
    p->setName(QStringLiteral("P"));
    p->setValues(values);
    doc->addPalette(p);
    return p->id();
}
}

void Precedence_Test::initTestCase()
{
    QVERIFY(m_settings.isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settings.path());
}

/* A head with a dimmer (the highest level wins) and an 8-bit pan of 255
   degrees (the last one wins), at 1.1. */
void Precedence_Test::init()
{
    m_doc = new Doc(this);
    QDir dir(QStringLiteral("../../../engine/test/iopluginstub"));
    dir.setFilter(QDir::Files);
    dir.setNameFilters(QStringList() << QString("*%1").arg(KExtPlugin));
    m_doc->ioPluginCache()->load(dir);
    QVERIFY(!m_doc->ioPluginCache()->plugins().isEmpty());
    m_stub = static_cast<IOPluginStub *>(m_doc->ioPluginCache()->plugins().at(0));
    QVERIFY(m_doc->inputOutputMap()->setOutputPatch(0, m_stub->name(), QString(), 0));
    m_parent = new QWidget;
#ifndef PRECEDENCE_NO_VC
    new VirtualConsole(NULL, m_doc);
#endif
    QLCFixtureDef *def = new QLCFixtureDef();
    def->setManufacturer(QStringLiteral("Test"));
    def->setModel(QStringLiteral("Head"));
    def->setType(QLCFixtureDef::MovingHead);
    QLCFixtureMode *mode = new QLCFixtureMode(def);
    mode->setName(QStringLiteral("3ch"));
    const QLCChannel::Group groups[] = { QLCChannel::Intensity, QLCChannel::Pan, QLCChannel::Tilt };
    const char *names[] = { "Dimmer", "Pan", "Tilt" };
    for (int i = 0; i < 3; ++i)
    {
        QLCChannel *ch = new QLCChannel();
        ch->setName(QLatin1String(names[i]));
        ch->setGroup(groups[i]);
        def->addChannel(ch);
        mode->insertChannel(ch, i);
    }
    QLCPhysical ph;
    ph.setFocusPanMax(255);
    ph.setFocusTiltMax(255);
    mode->setPhysical(ph);
    def->addMode(mode);
    m_spot = new Fixture(m_doc);
    m_spot->setName(QStringLiteral("Head 1"));
    m_spot->setFixtureDefinition(def, mode);
    m_spot->setAddress(0);
    QVERIFY(m_doc->addFixture(m_spot));
    m_doc->monitorProperties()->setFixturePosition(m_spot->id(), 0, 0, QVector3D(4000, 2000, 5));
    m_dimCh = 0;
    m_panCh = 1;
    m_dimAt = 0;
    m_panAt = 1;
    m_group = new FixtureGroup(m_doc);
    m_group->setName(QStringLiteral("Heads"));
    m_doc->addFixtureGroup(m_group);
    m_group->assignFixture(m_spot->id());
    m_group->setMaster(true);
    m_desk = new SimpleDeskEngine(m_doc);
}

void Precedence_Test::cleanup()
{
    m_doc->programmer()->focusSession()->stop();
    m_doc->programmer()->unparkAllFixtures();
    for (Function *f : m_doc->functions())
        f->stop(FunctionParent::master());
    tick();
    m_doc->setMode(Doc::Design);
    delete m_desk;
    m_desk = nullptr;
    delete m_parent;
#ifndef PRECEDENCE_NO_VC
    delete VirtualConsole::instance();
#endif
    m_parent = nullptr;
    m_plain = m_monitored = nullptr;
    delete m_doc;
    m_doc = nullptr;
}

void Precedence_Test::tick(int n)
{
    for (int i = 0; i < n; ++i)
    {
        /* On a thread of its own, as in the app: what a function stopped says
           is queued to the main thread, which claims the universes. */
        std::thread timer([this]() { m_doc->masterTimer()->timerTick(); });
        timer.join();
        QCoreApplication::processEvents();
        QList<Universe *> ua = m_doc->inputOutputMap()->claimUniverses();
        for (Universe *u : ua)
            u->processFaders();
        m_doc->inputOutputMap()->releaseUniverses(false);
    }
    QCoreApplication::processEvents();
}

int Precedence_Test::dim()
{
    return int(m_doc->inputOutputMap()->universe(0)->postGMValue(m_dimAt));
}

int Precedence_Test::pan()
{
    return int(m_doc->inputOutputMap()->universe(0)->postGMValue(m_panAt));
}

int Precedence_Test::sent(int address)
{
    return int(uchar(m_stub->m_universe.at(address < 0 ? m_dimAt : address)));
}

QList<Precedence_Test::Source> Precedence_Test::sources()
{
    QList<Source> out;
    MasterTimer *timer = m_doc->masterTimer();
    ShowTreeController *st = m_doc->showTree();
    const quint32 fid = m_spot->id();

    auto scene = [this, fid](const QString &name) {
        Scene *s = new Scene(m_doc);
        s->setName(name);
        m_doc->addFunction(s);
        s->setValue(fid, m_dimCh, 1);
        s->setValue(fid, m_panCh, 1);
        return s;
    };
    auto setScene = [this, fid](Scene *s, int d, int p) {
        s->setValue(fid, m_dimCh, uchar(d));
        s->setValue(fid, m_panCh, uchar(p));
    };

    // A held last look
    out << Source { "Last look", [this, fid](int d, int p) {
        LastLookEffect::ChannelHold a;
        a.fixtureId = fid;
        a.universeId = 0;
        a.address = m_dimAt;
        a.value = uchar(d);
        LastLookEffect::ChannelHold b = a;
        b.address = m_panAt;
        b.value = uchar(p);
        m_doc->lastLook()->hold({ a, b });
    }, [this]() { m_doc->lastLook()->clear(); }, Universe::Hold, false, true, false,
        // Starting a function lets the held look go where it plays.
        { "Timeline track (Background)", "Timeline track (Override)", "Cue",
          "Scene started by a button", "Hit" } };

    // The Timeline's own look (a track at Background)
    Scene *back = scene("Track");
    out << Source { "Timeline track (Background)", [=](int d, int p) {
        setScene(back, d, p);
        back->setFadePriority(Universe::Background);
        back->start(timer, FunctionParent::master());
    }, [back]() { back->stop(FunctionParent::master()); }, Universe::Background };

    // A track set to Override (ShowRunner lends its scenes the level)
    Scene *front = scene("Override track");
    out << Source { "Timeline track (Override)", [=](int d, int p) {
        setScene(front, d, p);
        front->setFadePriority(Universe::Override);
        front->start(timer, FunctionParent::master());
    }, [front]() { front->stop(FunctionParent::master()); }, Universe::Override, true };

    // A Show Tree cue
    const quint32 prod = st->addProduction("Show");
    const quint32 list = st->addCueList(prod, "Main");
    const quint32 cue = st->addCue(list, -1, "One");
    const quint32 cueDim = palette(m_doc, QLCPalette::Dimmer, { 1 });
    const quint32 cuePan = palette(m_doc, QLCPalette::Pan, { 1 });
    st->setTargetLook(cue, groupTarget(m_group->id()), st->lookForPalette(cueDim));
    st->setTargetLook(cue, groupTarget(m_group->id()), st->lookForPalette(cuePan));
    st->setCurrentProduction(prod);
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(list)->chaser));
    auto setPal = [this](quint32 d, quint32 p, int dv, int pv) {
        m_doc->palette(d)->setValue(dv);
        m_doc->palette(p)->setValue(pv);
    };
    out << Source { "Cue", [=, this](int d, int p) {
        setPal(cueDim, cuePan, d, p);
        ShowControl::Request r;
        r.command = ShowControl::Go;
        r.chaser = chaser->id();
        m_doc->showControl()->setGoGuardMs(0);
        m_doc->showControl()->setMainCueList(chaser->id());
        m_doc->showControl()->execute(r);
    }, [chaser]() { chaser->stop(FunctionParent::master()); } };

    // A scene from a Virtual Console button (Toggle)
    Scene *vc = scene("VC scene");
    out << Source { "Scene started by a button", [=](int d, int p) {
        setScene(vc, d, p);
        vc->start(timer, FunctionParent::master());
    }, [vc]() { vc->stop(FunctionParent::master()); } };

    // An effect look
    Scene *fx = new Scene(m_doc);
    fx->setName("Effect");
    m_doc->addFunction(fx);
    fx->addFixtureGroup(m_group->id());
    const QString js = m_scripts.filePath("hold.js");
    {
        QFile f(js);
        if (f.open(QIODevice::WriteOnly))
            f.write("(function() { var e = {}; e.apiVersion = 1; e.name = 'Hold';"
                    " e.params = [{ name: 'd', type: 'float', min: 0, max: 1, default: 0 },"
                    " { name: 'p', type: 'float', min: 0, max: 255, default: 0 }];"
                    " e.tick = function(fixtures, inputs, palettes, params) {"
                    "   return fixtures.map(function() { return { dimmer: params.d, pan: params.p }; }); };"
                    " return e; })()");
    }
    QLCPalette *ep = new QLCPalette(QLCPalette::Effect, m_doc);
    ep->setName("Hold");
    ep->setScriptPath(js);
    m_doc->addPalette(ep);
    fx->addPalette(ep->id());
    out << Source { "Effect", [=](int d, int p) {
        ep->setEffectParamValue("d", d / 255.0);
        ep->setEffectParamValue("p", double(p));
        fx->start(timer, FunctionParent::master());
    }, [fx]() { fx->stop(FunctionParent::master()); },
        // On top of its level, whatever comes after it (Universe::requestTopFader()).
        Universe::Override + 0.5, true };

#ifndef PRECEDENCE_NO_VC
    // Virtual Console sliders on the channels
    if (m_plain == nullptr)
    {
        for (bool monitor : { false, true })
        {
            VCSlider *s = new VCSlider(m_parent, m_doc);
            s->setID(monitor ? 2 : 1);
            s->setSliderMode(VCSlider::Level);
            s->addLevelChannel(fid, m_dimCh);
            s->addLevelChannel(fid, m_panCh);
            s->setChannelsMonitorEnabled(monitor);
            (monitor ? m_monitored : m_plain) = s;
        }
    }
    auto slider = [this](VCSlider *s, int d, int p, bool over) {
        // One value a slider: the pan follows the dimmer here (d, not p).
        Q_UNUSED(p)
        s->slotModeChanged(Doc::Operate);
        if (over)
            s->m_isOverriding = true;
        s->setSliderValue(uchar(d), false, true);
    };
    auto sliderOff = [](VCSlider *s) {
        s->m_isOverriding = false;
        s->slotModeChanged(Doc::Design);
    };
    out << Source { "VC slider", [=, this](int d, int p) { slider(m_plain, d, p, false); },
                    [=, this]() { sliderOff(m_plain); }, Universe::Auto, false, false };
    out << Source { "VC slider, monitored and moved", [=, this](int d, int p) { slider(m_monitored, d, p, true); },
                    [=, this]() { sliderOff(m_monitored); }, Universe::Override, true, false };

#endif
    // VC flash
    for (int kind = 0; kind < 3; ++kind)
    {
        Scene *f = scene(QString("Flash %1").arg(kind));
        const QStringList n { "Flash button", "Flash button, Force LTP", "Flash button, Override priority" };
        out << Source { n.at(kind), [=](int d, int p) {
            setScene(f, d, p);
            f->flash(timer, kind == 2, kind == 1);
        }, [f, timer]() { f->unFlash(timer); },
            double(kind == 2 ? Universe::Flashing : Universe::Auto), kind == 1 };
    }

    // The programmer
    out << Source { "Programmer", [=, this](int d, int p) {
        m_doc->programmer()->writeChannelLive(fid, m_dimCh, uchar(d));
        m_doc->programmer()->writeChannelLive(fid, m_panCh, uchar(p));
    }, [=, this]() {
        m_doc->programmer()->writeChannelLive(fid, m_dimCh, 0);
        m_doc->programmer()->clearProgrammerValues();
        /* Its fader is made once and kept: under what starts after it. A
           plain scene that is running takes the edit into itself. */
    }, -0.5, false, false, false, { "Timeline track (Background)", "Timeline track (Override)",
          "Scene started by a button" } };

    // Hits
    for (bool over : { false, true })
    {
        const quint32 hit = st->addHit(HitScope::Production, prod, over ? "Over" : "Hit");
        const quint32 layer = st->addLayer(hit, groupTarget(m_group->id()));
        const quint32 hd = palette(m_doc, QLCPalette::Dimmer, { 1 });
        const quint32 hp = palette(m_doc, QLCPalette::Pan, { 1 });
        st->setLayerLook(hit, layer, st->lookForPalette(hd));
        st->setLayerLook(hit, layer, st->lookForPalette(hp));
        if (over)
            st->setHitsOverride({ hit }, true);
        out << Source { over ? "Override hit" : "Hit", [=, this](int d, int p) {
            setPal(hd, hp, d, p);
            /* Held, as with its key down: let go, a hit with no Hold ends by
               itself after 200 ms, which is inside the twelve ticks of a pair
               (it did now and then on a busy machine). */
            st->holdHit(hit, QStringLiteral("test"));
            if (Function *c = m_doc->function(st->cue(hit)->collection))
                c->start(timer, FunctionParent::master());
        }, [=, this]() {
            st->letHit(hit, QStringLiteral("test"));
            if (Function *c = m_doc->function(st->cue(hit)->collection))
                c->stop(FunctionParent::master());
        }, double(over ? Universe::HitOverride : Universe::Auto), over };
    }

    // The desk
    out << Source { "Simple Desk", [this](int d, int p) {
        m_desk->setValue(uint(m_dimAt), uchar(d));
        m_desk->setValue(uint(m_panAt), uchar(p));
    }, [this]() {
        m_desk->resetChannel(uint(m_dimAt));
        m_desk->resetChannel(uint(m_panAt));
    }, Universe::Desk, true };

    // Highlight: full, always
    out << Source { "Highlight", [=, this](int, int) {
        m_doc->programmer()->setProgrammerSelection({ fid });
        m_doc->programmer()->setHighlightActive(true);
    }, [this]() {
        m_doc->programmer()->setHighlightActive(false);
        m_doc->programmer()->setProgrammerSelection({});
    }, Universe::Highlight, true, false, true };

    // Quick focus, on a mark
    StageTarget *aim = m_doc->monitorProperties()->addStageTarget();
    aim->setName(QStringLiteral("Mark"));
    aim->setPosition(QVector3D(5.0f, 6.0f, 0.0f));
    out << Source { "Quick focus", [=, this](int d, int) {
        FocusSession *s = m_doc->programmer()->focusSession();
        s->setFlashEnabled(false);
        FocusSession::Options o;
        o.fixtures = { fid };
        o.level = float(d) / 255.0f;
        o.first.kind = FocusSession::Reference::Target;
        o.first.id = aim->id();
        o.allowOperate = true;
        QString why;
        if (!s->start(o, &why))
            qWarning() << "focus" << why;
    }, [this]() { m_doc->programmer()->focusSession()->stop(); }, Universe::Focus, true, false };
    return out;
}

void Precedence_Test::allOff(const QList<Source> &all)
{
    for (const Source &s : all)
        s.off();
    tick(8);
}

/* What the page "What wins" says, worked out: the faders lowest first, the
   ones level with each other in the order they came; brightness takes the
   highest, unless a source takes the light outright, and everything else
   takes the last. */
int Precedence_Test::expected(const Source &first, int firstValue, const Source &second, int secondValue, bool brightness)
{
    const bool swap = second.level < first.level;
    const Source &high = swap ? first : second;
    const int l = swap ? secondValue : firstValue, h = swap ? firstValue : secondValue;
    if (!brightness || high.outright)
        return h;
    return qMax(l, h);
}

/* Each pair, in both orders, with the first at 80 and the second at 200 and
   the other way round. */
void Precedence_Test::everyPair()
{
    // The Simple Desk plays in Rehearsal, and only shows in Operate.
    QList<Source> all = sources();
    m_doc->setRehearsalMode(true);
    checkEveryPair(all);
    if (QTest::currentTestFailed())
        return;
    m_doc->setMode(Doc::Design);
    m_doc->setMode(Doc::Operate);
    takeDeskOut(&all);
    checkEveryPair(all);
}

/* In Operate the Simple Desk sends nothing; the rest are left in @p all */
void Precedence_Test::takeDeskOut(QList<Source> *all)
{
    for (int i = 0; i < all->size(); ++i)
        if (all->at(i).name == "Simple Desk")
        {
            allOff(*all);
            QCOMPARE(sent(), 0);
            all->at(i).on(200, 200);
            tick(8);
            QCOMPARE(sent(), 0);
            all->at(i).off();
            all->removeAt(i);
            return;
        }
    QFAIL("no Simple Desk among the sources");
}

void Precedence_Test::checkEveryPair(const QList<Source> &all)
{
    // Alone first: every one of them reaches the light.
    for (const Source &s : all)
    {
        allOff(all);
        s.on(200, 200);
        tick(8);
        QVERIFY2(qAbs(dim() - (s.full ? 255 : 200)) <= 2, qPrintable(QString("%1: %2").arg(s.name).arg(dim())));
        if (s.pan)
            QVERIFY2(qAbs(pan() - 200) <= 2, qPrintable(QString("%1: pan %2").arg(s.name).arg(pan())));
    }
    QStringList wrong;
    int checked = 0;
    for (int i = 0; i < all.size(); ++i)
        for (int j = i + 1; j < all.size(); ++j)
        {
            const Source &a = all.at(i), &b = all.at(j);
            if (a.settledBy.contains(b.name) || b.settledBy.contains(a.name))
                continue;
            for (bool firstA : { true, false })
                for (bool highA : { true, false })
                {
                    allOff(all);
                    const Source &one = firstA ? a : b, &two = firstA ? b : a;
                    const int v1 = highA == firstA ? 200 : 80, v2 = v1 == 200 ? 80 : 200;
                    one.on(v1, v1);
                    tick(6);
                    two.on(v2, v2);
                    tick(6);
                    const int want = expected(one, one.full ? 255 : v1, two, two.full ? 255 : v2, true);
                    ++checked;
                    if (qAbs(dim() - want) > 2)
                        wrong << QString("%1 at %2, then %3 at %4: brightness %5, not %6")
                                     .arg(one.name).arg(v1).arg(two.name).arg(v2).arg(dim()).arg(want);
                    if (!a.pan || !b.pan)
                        continue;
                    const int wantPan = expected(one, v1, two, v2, false);
                    if (qAbs(pan() - wantPan) > 2)
                        wrong << QString("%1 at %2, then %3 at %4: pan %5, not %6")
                                     .arg(one.name).arg(v1).arg(two.name).arg(v2).arg(pan()).arg(wantPan);
                }
        }
    allOff(all);
    QVERIFY2(wrong.isEmpty(), qPrintable(wrong.join('\n')));
    QVERIFY(checked > 200);
}

/* What comes after the sources does the same to every one of them: a group
   master and the Grand Master scale it, Blackout takes the brightness (a
   head stays where it points), Blind sends nothing. Then what STOP ALL
   lets go of. */
void Precedence_Test::theMastersAndTheStops()
{
    const QList<Source> all = sources();
    m_doc->setRehearsalMode(true);          // the Simple Desk only shows in Operate
    InputOutputMap *iom = m_doc->inputOutputMap();
    const QStringList stopped { "Timeline track (Background)", "Timeline track (Override)", "Cue", "Scene started by a button", "Effect",
                                "Hit", "Override hit", "Simple Desk", "Quick focus" };
    for (const Source &s : all)
    {
        allOff(all);
        s.on(200, 200);
        tick(8);
        const int up = s.full ? 255 : 200;
        auto is = [this, &s](const char *what, int want) {
            const bool ok = qAbs(sent() - want) <= 2;
            if (!ok)
                qWarning().noquote() << s.name << what << "sent" << sent() << "not" << want;
            return ok;
        };
        QVERIFY(is("alone", up));
        m_group->setMasterLevel(128);
        tick(4);
        QVERIFY(is("with the group master at half", up / 2));
        m_group->setMasterLevel(255);
        iom->setGrandMasterValue(128);
        tick(4);
        QVERIFY(is("with the Grand Master at half", up / 2));
        iom->setGrandMasterValue(255);
        const int aim = sent(m_panAt);
        iom->setBlackout(true);
        tick(4);
        QVERIFY(is("in Blackout", 0));
        if (s.pan)
            QCOMPARE(sent(m_panAt), aim);
        iom->setBlackout(false);
        tick(4);
        QVERIFY(is("after Blackout", up));
        iom->setOutputInhibited(true);
        m_stub->m_universe.fill(char(9));
        tick(4);
        QVERIFY(is("in Blind (nothing sent)", 9));
        iom->setOutputInhibited(false);
        tick(4);
        QVERIFY(is("after Blind", up));
        m_doc->showControl()->allOff(ShowControl::RouteKey);
        tick(20);
        if (stopped.contains(s.name))
            QVERIFY(is("after STOP ALL", 0));
    }

    // Park: over all of them but the Simple Desk.
    allOff(all);
    const Source &cue = all.at(3);
    QCOMPARE(cue.name, QString("Cue"));
    cue.on(200, 200);
    tick(8);
    m_doc->programmer()->parkFixtures({ m_spot->id() });
    cue.off();
    for (const Source &s : all)
    {
        const int want = s.name == "Simple Desk" ? 80 : 200;
        s.on(80, 80);
        tick(6);
        QVERIFY2(sent() == want && sent(m_panAt) == want, qPrintable(s.name));
        s.off();
        tick(6);
    }
    // It goes past the Grand Master and STOP ALL, and not past Blackout.
    iom->setGrandMasterValue(0);
    tick();
    QCOMPARE(sent(), 200);
    iom->setGrandMasterValue(255);
    m_doc->showControl()->allOff(ShowControl::RouteKey);
    tick(20);
    QCOMPARE(sent(), 200);
    iom->setBlackout(true);
    tick();
    QCOMPARE(sent(), 0);
    iom->setBlackout(false);
}

/* Each kind of thing, in each mode: which hand reaches it. */
void Precedence_Test::kindsOfThing()
{
    struct Kind { QString name; QLCFixtureDef::FixtureType type; QLCPhysical::LaserClass laser; bool showOnly; int behaviour = -1; };
    const QList<Kind> kinds {
        { "Wash", QLCFixtureDef::ColorChanger, QLCPhysical::NoLaserClass, false },
        { "Main curtain", QLCFixtureDef::Other, QLCPhysical::NoLaserClass, false, Fixture::MachineryBehaviour },
        { "Kabuki drop", QLCFixtureDef::Other, QLCPhysical::NoLaserClass, false, Fixture::OneShotBehaviour },
        { "Power relay", QLCFixtureDef::Other, QLCPhysical::NoLaserClass, false },
        { "Laser none", QLCFixtureDef::Laser, QLCPhysical::NoLaserClass, false },
        { "Laser two", QLCFixtureDef::Laser, QLCPhysical::LaserClass2, false },
        { "Laser two held", QLCFixtureDef::Laser, QLCPhysical::LaserClass2, true },
        { "Laser threeR", QLCFixtureDef::Laser, QLCPhysical::LaserClass3R, false },
        { "Laser four", QLCFixtureDef::Laser, QLCPhysical::LaserClass4, false },
        { "Laser unknown", QLCFixtureDef::Laser, QLCPhysical::LaserClassUnknown, false },
        { "Flame bar", QLCFixtureDef::Effect, QLCPhysical::NoLaserClass, false },
        { "CO2 cannon", QLCFixtureDef::Effect, QLCPhysical::NoLaserClass, false },
        { "Confetti cannon", QLCFixtureDef::Effect, QLCPhysical::NoLaserClass, false },
        { "Hazer", QLCFixtureDef::Hazer, QLCPhysical::NoLaserClass, false } };
    ShowTreeController *st = m_doc->showTree();
    const quint32 prod = st->addProduction("Show");
    const quint32 list = st->addCueList(prod, "Main");
    const quint32 cue = st->addCue(list, -1, "One");
    const quint32 hit = st->addHit(HitScope::Production, prod, "Over");
    const quint32 full = palette(m_doc, QLCPalette::Dimmer, { 255 });
    QList<Fixture *> fx;
    int address = 10;
    for (const Kind &k : kinds)
    {
        QLCFixtureDef *def = new QLCFixtureDef();
        def->setManufacturer("Test");
        def->setModel("Unit " + QString::number(address));
        def->setType(k.type);
        QLCChannel *ch = new QLCChannel();
        ch->setName("Level");
        ch->setGroup(QLCChannel::Intensity);
        def->addChannel(ch);
        QLCFixtureMode *mode = new QLCFixtureMode(def);
        mode->setName("1ch");
        mode->insertChannel(ch, 0);
        QLCPhysical ph;
        ph.setLaserClass(k.laser);
        mode->setPhysical(ph);
        def->addMode(mode);
        Fixture *f = new Fixture(m_doc);
        f->setName(k.name);
        f->setFixtureDefinition(def, mode);
        f->setAddress(quint32(address++));
        if (k.behaviour >= 0)
            f->setBehaviourSetting(k.behaviour);
        if (k.showOnly)
            f->setOutputRules(Fixture::ShowOnly);
        QVERIFY(m_doc->addFixture(f));
        fx << f;
        FixtureGroup *g = new FixtureGroup(m_doc);
        g->setName(k.name);
        m_doc->addFixtureGroup(g);
        g->assignFixture(f->id());
        st->setTargetLook(cue, groupTarget(g->id()), st->lookForPalette(full));
        const quint32 layer = st->addLayer(hit, groupTarget(g->id()));
        st->setLayerLook(hit, layer, st->lookForPalette(full));
    }
    st->setHitsOverride({ hit }, true);
    st->setCurrentProduction(prod);
    m_doc->outputRuleKeeper()->rebuild();
    m_doc->showControl()->setGoGuardMs(0);
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(st->cueList(list)->chaser));
    Function *hitFn = m_doc->function(st->cue(hit)->collection);
#ifndef PRECEDENCE_NO_VC
    VCSlider slider(m_parent, m_doc);
    slider.setSliderMode(VCSlider::Level);
    for (Fixture *f : fx)
        slider.addLevelChannel(f->id(), 0);
#endif

    struct Act { QString name; std::function<void()> on, off; };
    const QList<Act> acts {
        { "pick cue", [&]() { st->previewCue(cue); }, [&]() { st->previewCue(0xFFFFFFFF); } },
        { "GO", [&]() {
            ShowControl::Request r;
            r.command = ShowControl::Go;
            r.chaser = chaser->id();
            m_doc->showControl()->setMainCueList(chaser->id());
            m_doc->showControl()->run(r, ShowControl::RouteKey); },
          [&]() { chaser->stop(FunctionParent::master()); } },
        { "override hit", [&]() { hitFn->start(m_doc->masterTimer(), FunctionParent::master()); },
          [&]() { hitFn->stop(FunctionParent::master()); } },
#ifndef PRECEDENCE_NO_VC
        { "VC slider", [&]() { slider.slotModeChanged(Doc::Operate); slider.setSliderValue(255, false, true); },
          [&]() { slider.setSliderValue(0, false, true); tick(3); slider.slotModeChanged(Doc::Design); } },
#endif
        { "Simple Desk", [&]() { for (Fixture *f : fx) m_desk->setValue(f->address(), 255); },
          [&]() { for (Fixture *f : fx) m_desk->resetChannel(f->address()); } },
        { "Highlight", [&]() { QList<quint32> ids; for (Fixture *f : fx) ids << f->id();
            m_doc->programmer()->setProgrammerSelection(ids); m_doc->programmer()->setHighlightActive(true); },
          [&]() { m_doc->programmer()->setHighlightActive(false); m_doc->programmer()->setProgrammerSelection({}); } } };
    const QStringList machines { "Main curtain", "Kabuki drop", "Power relay" };
    const QStringList hazards { "Laser none", "Laser threeR", "Laser four", "Laser unknown", "Flame bar",
                                "CO2 cannon", "Confetti cannon", "Hazer" };
    const QStringList modes { "Design", "Rehearsal", "Operate" };
    for (int m = 0; m < 3; ++m)
    {
        for (const Act &a : acts)
        {
            m_doc->setMode(Doc::Design);
            tick(10);
            if (m == 1)
                m_doc->setRehearsalMode(true);
            else if (m == 2)
                m_doc->setMode(Doc::Operate);
            tick(10);
            a.on();
            tick(30);
            for (int i = 0; i < fx.size(); ++i)
            {
                const QString name = kinds.at(i).name;
                // Highlight leaves machinery alone: that rule has its own test.
                if (a.name == "Highlight" && machines.contains(name))
                    continue;
                bool reaches = true;
                if (hazards.contains(name))
                    reaches = false;                        // not armed: nothing does
                else if (a.name == "pick cue" && m > 0)
                    reaches = false;                        // a pick waits for GO outside Design
                else if (a.name == "Simple Desk" && m == 2)
                    reaches = false;                        // it only shows in Operate
                else if (machines.contains(name))
                    reaches = a.name != "pick cue";         // only a command moves one
                else if (kinds.at(i).showOnly)
                    reaches = m > 0 && a.name != "pick cue" && a.name != "Highlight";
                const int out = sent(int(fx.at(i)->address()));
                QVERIFY2((out > 0) == reaches, qPrintable(QString("%1: %2 on %3 sends %4")
                                                              .arg(modes.at(m), a.name, name).arg(out)));
            }
            a.off();
            tick(10);
        }
    }

    // STOP ALL: the lights out, the curtain where it is until the next GO.
    auto level = [&](const char *name) {
        for (int i = 0; i < fx.size(); ++i)
            if (kinds.at(i).name == QLatin1String(name))
                return sent(int(fx.at(i)->address()));
        return -1;
    };
    m_doc->setMode(Doc::Operate);
    tick(10);
    m_doc->showControl()->allOff(ShowControl::RouteKey);
    tick(20);
    QCOMPARE(level("Wash"), 0);
    const int stoppedAt = level("Main curtain");
    hitFn->start(m_doc->masterTimer(), FunctionParent::master());
    tick(10);
    QCOMPARE(level("Wash"), 255);
    QCOMPARE(level("Main curtain"), stoppedAt);
    hitFn->stop(FunctionParent::master());
    tick(10);
    QCOMPARE(level("Main curtain"), stoppedAt);
    acts.at(1).on();
    QTRY_COMPARE((tick(1), level("Main curtain")), 255);
    m_doc->showControl()->allOff(ShowControl::RouteKey);
    tick(20);
    QCOMPARE(level("Wash"), 0);
    QCOMPARE(level("Main curtain"), 255);
}

QTEST_MAIN(Precedence_Test)
