/*
  Q Light Controller Plus
  pmjoverlay.cpp

  Licensed under the Apache License, Version 2.0 (the "License");
*/

#include <QStatusBar>
#include <QColor>
#include <QTimer>
#include <QScopedPointer>
#include <QDebug>

#include "pmjoverlay.h"
#include "controlowners.h"
#include "boardtransport.h"
#include "controlmap.h"
#include "blackoutkeyguard.h"
#include "footerbar.h"
#include "surfacepages.h"
#include "pageset.h"
#include "deskrecord.h"
#include "doc.h"
#include "inputoutputmap.h"
#include "inputpatch.h"
#include "universe.h"
#include "programmercontroller.h"
#include "app.h"
#include "programmingmanager.h"
#include "qlcpalette.h"
#include "function.h"
#include "scene.h"
#include "fixture.h"
#include "fixturegroup.h"
#include "qlcchannel.h"
#include "showcontrol.h"
#include "showtreecontroller.h"
#include "mastertimer.h"
#include "cuerunner.h"
#include "chaser.h"
#include "qlcinputprofile.h"
#include "qlcinputchannel.h"
#include "surfacelayout.h"
#include "controlsurface.h"

const QString PMJOverlay::deviceId = QStringLiteral("PMJ Black 1");

// The board's controls and their roles are data: the <Role> of each channel
// of the PMJ's surface type (resources/inputprofiles/PMJ-Black-1.qxi), read
// from the copy built into the engine (SurfaceLayout::builtInTypePath()),
// never from whatever profile is patched: the overlay knows its board
// whether or not it is patched yet, and an edited copy of the profile can't
// break the binding (a type is fixed, Q307). pmjsim_test holds it to the
// table this file had before.
namespace {

namespace CS = ControlSurface;

struct PmjControl
{
    quint32 channel;
    QString name;
    ControlSurface::Kind kind;
    bool hasFeedback;   // a button: the profile gives it a <Feedback> range (a lamp)
    ControlSurface::Role role;
};

const QList<PmjControl> &pmjControls()
{
    static const QList<PmjControl> controls = []() {
        QList<PmjControl> out;
        QScopedPointer<QLCInputProfile> prof(
            QLCInputProfile::loader(SurfaceLayout::builtInTypePath(QStringLiteral("PMJ-Black-1.qxi"))));
        if (prof.isNull())
        {
            qWarning() << "PMJ overlay: its surface type (PMJ-Black-1.qxi) is not built in";
            return out;
        }
        QMapIterator<quint32, QLCInputChannel *> it(prof->channels());
        while (it.hasNext())
        {
            it.next();
            const QLCInputChannel *ich = it.value();
            PmjControl pc;
            pc.channel = it.key();
            pc.name = ich->name();
            pc.kind = ich->type() == QLCInputChannel::Slider ? CS::Kind::Fader
                      : ich->type() == QLCInputChannel::Button ? CS::Kind::Button
                                                               : CS::Kind::Encoder;
            pc.hasFeedback = ich->type() == QLCInputChannel::Button;
            /* The Master fader's role is the GrandMaster: the overlay's
               "Level -1" (slotRoleActivated()), as it always was */
            /* ... on a continuous control only (Q368): a button would jump
               the stage to full and back to black. */
            const bool gmHere = ich->role() == QLatin1String("GrandMaster")
                                && ich->type() != QLCInputChannel::Button;
            pc.role = gmHere ? CS::Role(CS::RoleType::Level, -1)
                             : ich->role() == QLatin1String("GrandMaster") ? CS::Role()
                                                                          : CS::roleFromText(ich->role());
            out << pc;
        }
        return out;
    }();
    return controls;
}

quint32 roleChannel(const CS::Role &role)
{
    for (const PmjControl &pc : pmjControls())
        if (pc.role == role)
            return pc.channel;
    return 0xFFFFFFFF;
}

// OpenDeck packs blink speed into the low bits of the same byte that carries
// brightness (see qlcplus-midi-profiler's README, "OpenDeck LED values are
// not just brightness") — only every 4th level is steady. Snap any requested
// brightness to the nearest steady level so a state change never
// accidentally sets a control blinking.
const int kSteadyLevels[] = { 0, 15, 31, 47, 63, 79, 95, 111, 127 };

// The profile's own lamp levels (PMJ-Black-1.qxi,
// <Feedback LowerValue="15" UpperValue="127"/>): dim, and lit.
const int kProfileDim = 15;
const int kProfileLit = 127;
/* OpenDeck reads a blink from the same value (qlcplus-midi-profiler's
   README, "OpenDeck LED values are not just brightness"): at 16 and over,
   (value % 16) / 4 is 0: 1000 ms, 1: 500 ms, 2: 250 ms, 3: steady. 119 is
   near full brightness, blinking every 500 ms -- the board's own timer, so
   every blinking lamp is in step and nothing is resent to make it blink. */
const int kBlinkLevel = 119;

int levelForState(ControlSurface::State st)
{
    switch (st)
    {
        case ControlSurface::State::Empty:    return 0;
        case ControlSurface::State::Valid:    return kProfileDim;
        case ControlSurface::State::Selected: return kProfileLit;
        case ControlSurface::State::Active:   return kBlinkLevel;
    }
    return 0;
}
quint32 goChannel() { return roleChannel(CS::Role(CS::RoleType::Transport, CS::Go)); }
quint32 backChannel() { return roleChannel(CS::Role(CS::RoleType::Transport, CS::Back)); }
// Level 1: the strips' faders run on from here
quint32 firstStrip() { return roleChannel(CS::Role(CS::RoleType::Level, 1)); }

int snapToSteadyLevel(int level)
{
    int best = kSteadyLevels[0];
    int bestDist = qAbs(level - best);
    for (int candidate : kSteadyLevels)
    {
        int dist = qAbs(level - candidate);
        if (dist < bestDist)
        {
            best = candidate;
            bestDist = dist;
        }
    }
    return best;
}

} // namespace

QString PMJOverlay::controlName(quint32 channel)
{
    for (const PmjControl &pc : pmjControls())
        if (pc.channel == channel)
            return pc.name;
    return QString();
}

QList<quint32> PMJOverlay::controlChannels()
{
    /* Only the controls slotRoleActivated() acts on: a button with no role
       of its own here (Favorites; the Down row, whose hits the Control Map
       plays), the transport and the encoders past pan
       and tilt are free for a trigger or the stop (control-surfaces.md,
       "Check it on the real device" 6-7). Go and Back GO and Back the Run
       tab's list only while the show has learned nothing on them
       (showOwns()): a trigger learned there is theirs instead. */
    QList<quint32> out;
    for (const PmjControl &pc : pmjControls())
    {
        const ControlSurface::RoleType t = pc.role.type;
        if (t == ControlSurface::RoleType::None || t == ControlSurface::RoleType::Transport)
            continue;
        if (t == ControlSurface::RoleType::Param && pc.role.index > 2)
            continue;
        out << pc.channel;
    }
    return out;
}

PMJOverlay::PMJOverlay(Doc *doc, ControlSurfaceEngine *engine, App *app, QObject *parent)
    : QObject(parent)
    , m_doc(doc)
    , m_engine(engine)
    , m_app(app)
{
    Q_ASSERT(m_doc != nullptr);
    Q_ASSERT(m_engine != nullptr);
    Q_ASSERT(m_app != nullptr);

    registerDevice();

    /* Its pages are a page set (PMJ-Black-1.Pages.pageset.json): the mode
       keys pick the page, SurfacePages has it; the overlay still hears its
       faders and encoders (setOverlaid()) and does the page's two rules,
       "look-level" and "group-intensity". An attribute on a page (Fix
       Cont's colour, the encoders' pan) is the Workbench's, as an encoder's. */
    SurfacePages *pages = m_doc->controlMap()->surfacePages();
    pages->setOverlaid(deviceId);
    connect(pages, &SurfacePages::pageChanged, this, [this](quint32 universe) {
        if (int(universe) != m_universe)
            return;
        m_pickups.clear();      // another page: every fader picks up again
        m_engine->refreshDevice(deviceId);
    });
    connect(m_doc->programmer(), &ProgrammerController::programmerSelectionChanged,
            this, [this]() { m_pickups.clear(); });
    connect(m_doc, &Doc::modeChanged, this, [this]() { m_pickups.clear(); });
    connect(pages, &SurfacePages::setsChanged, this, [this]() { m_engine->refreshDevice(deviceId); });

    /* A show listener (Q309): never a control this computer's desk has,
       so a desk role on a PMJ control is not also the overlay's. */
    connect(m_doc->inputOutputMap(), SIGNAL(showInputValueChanged(quint32,quint32,uchar,QString)),
            this, SLOT(slotInputValueChanged(quint32,quint32,uchar,QString)));
    connect(m_engine, &ControlSurfaceEngine::roleActivated,
            this, &PMJOverlay::slotRoleActivated);

    // The board is found by its patch: follow a (re)patch and a profile change.
    auto rescan = [this]() {
        findKnownUniverse();
        m_engine->refreshDevice(deviceId);
    };
    connect(m_doc->inputOutputMap(), &InputOutputMap::inputPatchChanged, this, rescan);
    connect(m_doc->inputOutputMap(), &InputOutputMap::profileChanged, this, rescan);

    connect(m_doc->inputOutputMap(), &InputOutputMap::blackoutChanged,
            this, &PMJOverlay::slotBlackoutChanged);
    connect(m_doc->inputOutputMap(), &InputOutputMap::outputInhibitedChanged,
            this, &PMJOverlay::slotOutputInhibitedChanged);
    connect(m_doc->inputOutputMap(), &InputOutputMap::grandMasterValueChanged,
            this, &PMJOverlay::slotGrandMasterValueChanged);
    // A key the show learns or lets go of changes who lights it.
    connect(m_doc->controlMap(), &ControlMap::bindingsChanged,
            this, [this]() { m_engine->refreshDevice(deviceId); });
    // ...and one this computer's desk takes or lets go of.
    if (m_doc->deskRecord() != nullptr)
        connect(m_doc->deskRecord(), &DeskRecord::changed,
                this, [this]() { m_engine->refreshDevice(deviceId); });
    /* The board went away or came back: a Go or Back it held never lets
       go, so its next press is a press (the dump guard judges it). */
    auto forgetHeld = [this](quint32 universe) {
        if (int(universe) == m_universe)
            m_transportDown.clear();
    };
    connect(m_doc->inputOutputMap(), &InputOutputMap::inputDeviceConnected, this, forgetHeld);
    connect(m_doc->inputOutputMap(), &InputOutputMap::inputDeviceDisconnected, this, forgetHeld);
    // A controller's setup (Identify) gave the board's lights back: ours again.
    connect(m_doc->inputOutputMap(), &InputOutputMap::boardLampsReleased, this, [this](quint32 universe) {
        if (int(universe) == m_universe && !m_engine.isNull())
            m_engine->refreshDevice(deviceId);
    });
    connect(m_doc->programmer(), &ProgrammerController::programmerSelectionChanged,
            this, [this]() { m_engine->refreshDevice(deviceId); });

    /* Go and Back light on what the Run tab's GO and Back can do now
       (CueRunner::canGo() / canBack()): follow every GO, stop, list change
       and mode change -- once per turn of the event loop, and only when one
       of the two lamps changed (scheduleTransportLamps()). Queued: a GO can
       arrive on a plugin's thread, a function start on the MasterTimer's. */
    ShowControl *sc = m_doc->showControl();
    connect(sc, &ShowControl::cueTaken, this, &PMJOverlay::scheduleTransportLamps, Qt::QueuedConnection);
    connect(sc, &ShowControl::cueListStopped, this, &PMJOverlay::scheduleTransportLamps, Qt::QueuedConnection);
    connect(sc, &ShowControl::commandHandled, this, &PMJOverlay::scheduleTransportLamps, Qt::QueuedConnection);
    connect(sc, &ShowControl::mainCueListChanged, this, &PMJOverlay::scheduleTransportLamps, Qt::QueuedConnection);
    connect(m_doc->controlMap(), &ControlMap::runTabListChanged, this, &PMJOverlay::scheduleTransportLamps);
    connect(m_doc, &Doc::modeChanged, this, &PMJOverlay::scheduleTransportLamps);
    if (m_doc->showTree() != nullptr)
        connect(m_doc->showTree(), &ShowTreeController::changed, this, &PMJOverlay::scheduleTransportLamps);
    if (m_doc->masterTimer() != nullptr)
    {
        connect(m_doc->masterTimer(), &MasterTimer::functionStarted, this,
                &PMJOverlay::scheduleTransportLamps, Qt::QueuedConnection);
        connect(m_doc->masterTimer(), &MasterTimer::functionStopped, this,
                &PMJOverlay::scheduleTransportLamps, Qt::QueuedConnection);
    }

    /* The workspace is loaded AFTER App::startup() builds this overlay (see
       main.cpp), so at this point no universe has an input patch yet and the
       scan below finds nothing -- which is why the board came up dark after a
       restart and stayed dark until something was pressed. Re-scan whenever a
       document finishes loading, which is the moment the patch that names this
       board actually exists. */
    connect(m_doc, &Doc::loaded, this, [this]() {
        findKnownUniverse();
        m_engine->refreshDevice(deviceId);
    });

    /* The lamp log: what went out on the board's feedback line, whoever
       sent it (PMJ Lamp Log, docs/features/control-surfaces.md). */
    connect(m_doc->inputOutputMap(), &InputOutputMap::feedbackSent, this,
            [this](quint32 universe, quint32 channel, uchar value, const QVariant &params) {
        if (int(universe) != m_universe)
            return;
        LampEntry e;
        e.at = QDateTime::currentDateTime();
        e.channel = channel;
        e.value = value;
        e.profileChannel = params.isValid() ? params.toInt() : -1;
        m_lampLog << e;
        while (m_lampLog.size() > 200)
            m_lampLog.removeFirst();
        emit lampLogged();
    });
    m_testTimer.setInterval(lampTestStepMs());
    connect(&m_testTimer, &QTimer::timeout, this, &PMJOverlay::lampTestNext);

    findKnownUniverse();
    m_engine->refreshDevice(deviceId);
}

QString PMJOverlay::lampMeaning(int velocity)
{
    if (velocity == 0)
        return tr("dark");
    if (velocity < 16)
        return tr("dim");
    switch ((velocity % 16) / 4)
    {
        case 0: return tr("blinking every second");
        case 1: return tr("blinking every 500 ms");
        case 2: return tr("blinking every 250 ms");
        default: break;
    }
    return velocity == kProfileLit ? tr("lit") : tr("steady");
}

QString PMJOverlay::lampLine(const QDateTime &at, quint32 channel, uchar value, int profileChannel)
{
    const quint32 c = channel & 0x0FFF;
    const int bits = int(channel >> 12) & 0x0F;
    const int velocity = int(value >> 1) & 0x7F;      // as the MIDI plugin sends it (DMX2MIDI)
    QString name = controlName(channel);
    if (name.isEmpty())
        name = QStringLiteral("#%1").arg(channel);
    /* The MIDI channel by the plugin's rule (QLCMIDIProtocol::
       feedbackMidiChannel()): the control's own when it names one. */
    QString where;
    int midiCh = -1;
    if (profileChannel < 0 && bits != 0)
    {
        midiCh = bits;
        where = tr("ch %1").arg(bits + 1);
    }
    else
        where = tr("the feedback line's channel");
    QString what;
    uchar status = 0, d1 = 0;
    if (c >= 128 && c <= 255)
    {
        what = tr("note %1").arg(int(c) - 128);
        status = 0x90;
        d1 = uchar(c - 128);
    }
    else if (c <= 127)
    {
        what = tr("CC %1").arg(int(c));
        status = 0xB0;
        d1 = uchar(c);
    }
    else
        what = tr("channel %1").arg(int(c));
    QString bytes;
    if (status != 0 && midiCh >= 0)
        bytes = QStringLiteral("  [%1 %2 %3]").arg(int(status) | midiCh, 2, 16, QLatin1Char('0'))
                    .arg(int(d1), 2, 16, QLatin1Char('0')).arg(velocity, 2, 16, QLatin1Char('0'));
    return QStringLiteral("%1  %2  %3 %4  %5 %6%7")
        .arg(at.toString(QStringLiteral("HH:mm:ss.zzz")), name, what, where)
        .arg(velocity).arg(lampMeaning(velocity), bytes);
}

QStringList PMJOverlay::lampLog() const
{
    QStringList out;
    for (const LampEntry &e : m_lampLog)
        out << lampLine(e.at, e.channel, e.value, e.profileChannel);
    return out;
}

QList<int> PMJOverlay::lampTestLevels()
{
    // Every steady level, then each of OpenDeck's three blinks, then dark.
    return { 15, 31, 47, 63, 79, 95, 111, 127, 112, kBlinkLevel, 123, 0 };
}

void PMJOverlay::startLampTest(quint32 channel)
{
    if (m_universe < 0)
    {
        m_testText = tr("No PMJ Blackout X1 is patched: nothing to test.");
        emit lampTestStepped(m_testText);
        return;
    }
    m_testChannel = channel;
    m_testStep = -1;
    lampTestNext();
    m_testTimer.start();
}

void PMJOverlay::stopLampTest()
{
    if (m_testStep < 0)
        return;
    m_testTimer.stop();
    m_testStep = -1;
    m_testText.clear();
    emit lampTestStepped(QString());
    if (!m_engine.isNull())
        m_engine->refreshDevice(deviceId);   // its own lamp again
}

void PMJOverlay::lampTestNext()
{
    const QList<int> levels = lampTestLevels();
    if (++m_testStep >= levels.size() || m_universe < 0)
    {
        stopLampTest();
        return;
    }
    const int v = levels.at(m_testStep);
    m_testText = tr("Lamp test %1 of %2: %3 at %4 -- it should be %5. A colour means its LED is RGB: "
                    "say which.").arg(m_testStep + 1).arg(levels.size())
                     .arg(controlName(m_testChannel)).arg(v).arg(lampMeaning(v));
    m_doc->inputOutputMap()->sendFeedBack(quint32(m_universe), m_testChannel,
                                          uchar(v >= 127 ? 255 : v * 2), QVariant());
    emit lampTestStepped(m_testText);
}

bool PMJOverlay::isPmjUniverse(quint32 universe) const
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    Universe *u = iom == nullptr ? nullptr : iom->universe(universe);
    InputPatch *patch = u == nullptr ? nullptr : u->inputPatch();
    return patch != nullptr && patch->profileName().compare(deviceId, Qt::CaseInsensitive) == 0;
}

bool PMJOverlay::refuseInOperate(bool encoder)
{
    // The Encoder bank's rule (EncoderBank::operateRefuses()): in Operate the
    // controls do not edit a palette, and say so, not more than once a second.
    if (m_doc->mode() != Doc::Operate)
        return false;
    QElapsedTimer &at = m_refusedAt[encoder ? 1 : 0];
    if (!at.isValid() || at.elapsed() >= 1000)
    {
        at.start();
        m_lastRefusal = encoder ? tr("Encoders are off in Operate -- switch to Design to edit.")
                                : tr("Faders are off in Operate -- switch to Design to edit.");
        FooterBar::problem(m_app, m_lastRefusal, 6000);
        emit refused(m_lastRefusal);
    }
    return true;
}

void PMJOverlay::findKnownUniverse()
{
    m_warnedSecond.clear();
    // The board is the universe whose input patch names the PMJ Black 1
    // profile, and only that one: input from any other universe is not
    // the PMJ's, whatever its channel numbers.
    InputOutputMap *iom = m_doc->inputOutputMap();
    const int was = m_universe;
    m_universe = -1;
    for (quint32 u = 0; u < iom->universesCount(); u++)
    {
        if (isPmjUniverse(u))
        {
            m_universe = int(u);
            break;
        }
    }
    // A hit learned on the board blinks while it runs, as the board's own lamps.
    ControlMap *cm = m_doc->controlMap();
    if (cm != nullptr && was != m_universe)
    {
        if (was >= 0)
            cm->setRunningLampValue(quint32(was), -1);
        if (m_universe >= 0)
            cm->setRunningLampValue(quint32(m_universe), kBlinkLevel * 2);
    }
}

PMJOverlay::~PMJOverlay()
{
    // App owns both this overlay and the engine. If the engine went first,
    // the QPointer is already null and there is nothing left to unregister.
    if (m_engine.isNull() == false)
        m_engine->unregisterDevice(deviceId);
}

QList<quint32> PMJOverlay::sceneTargetFixtures() const
{
    QList<quint32> fixtures;
    ProgrammingManager *pm = programmingManager();
    quint32 sceneId = pm ? pm->currentSceneId() : Function::invalidId();
    Scene *scene = sceneId != Function::invalidId()
                       ? qobject_cast<Scene *>(m_doc->function(sceneId)) : nullptr;
    if (!scene)
        return fixtures;

    for (quint32 gid : scene->fixtureGroups())
    {
        FixtureGroup *g = m_doc->fixtureGroup(gid);
        if (!g)
            continue;
        for (quint32 fid : g->fixtureList())
            if (!fixtures.contains(fid))
                fixtures.append(fid);
    }
    for (quint32 fid : scene->fixtures())
        if (!fixtures.contains(fid))
            fixtures.append(fid);

    return fixtures;
}

const PageSet::Binding *PMJOverlay::pageBinding(quint32 channel) const
{
    SurfacePages *pages = m_doc->controlMap()->surfacePages();
    if (m_universe >= 0 && pages->pageSet(quint32(m_universe)).isValid())
        return pages->bindingFor(quint32(m_universe), channel);
    // Not found on a universe yet: the set's first page (Looks), as before pages.
    static const PageSet fallback = PageSet::defaultFor(deviceId);
    return fallback.binding(0, channel);
}

bool PMJOverlay::pageRule(int index, const QString &rule) const
{
    const PageSet::Binding *b = pageBinding(firstStrip() + quint32(index) - 1);
    return b != nullptr && b->param == rule;
}

bool PMJOverlay::faderInUse(int index) const
{
    // The Looks page's rule (look-level) only: another page's faders are its own.
    return pageRule(index, QStringLiteral("look-level")) && lookFaderInUse(index);
}

bool PMJOverlay::pickedUp(int index, uchar value, int current)
{
    if (current < 0)
        return true;    // nothing to pick up: nothing is written either
    FaderPickup &p = m_pickups[index];
    p.setSource(quint32(qMax(0, m_universe)), firstStrip() + quint32(index) - 1);
    return p.accept(value, current);
}

int PMJOverlay::lookLevel(int index) const
{
    if (lookFaderInUse(index))
    {
        QLCPalette *pal = m_doc->palette(programmingManager()->currentPaletteId());
        if (pal->type() == QLCPalette::Dimmer)
            return pal->value().toInt();
        const QColor rgb = pal->rgbValue();
        QColor wauv = pal->wauvValue();
        if (!wauv.isValid())
            wauv = QColor(0, 0, 0);
        const int parts[6] = { rgb.red(), rgb.green(), rgb.blue(), wauv.red(), wauv.green(), wauv.blue() };
        return index >= 1 && index <= 6 ? parts[index - 1] : -1;
    }
    if (index < 1 || index > 6 || m_doc->programmer() == nullptr)
        return -1;
    const QList<quint32> sel = m_doc->programmer()->programmerSelection();
    if (index - 1 >= sel.size())
        return -1;
    return liveLevel(sel.at(index - 1));
}

int PMJOverlay::liveLevel(quint32 fixtureId) const
{
    Fixture *fxi = m_doc->fixture(fixtureId);
    const quint32 ch = fxi != nullptr ? fxi->channelNumber(QLCChannel::Intensity, QLCChannel::MSB)
                                      : QLCChannel::invalid();
    if (ch == QLCChannel::invalid())
        return -1;
    return m_doc->programmerValues().value(fixtureId).value(ch, 0);
}

int PMJOverlay::groupLevel(int index) const
{
    ProgrammingManager *pm = programmingManager();
    const quint32 sceneId = pm != nullptr ? pm->currentSceneId() : Function::invalidId();
    Scene *scene = sceneId != Function::invalidId() ? qobject_cast<Scene *>(m_doc->function(sceneId)) : nullptr;
    if (scene == nullptr || index < 1 || index > scene->fixtureGroups().size())
        return -1;
    FixtureGroup *g = m_doc->fixtureGroup(scene->fixtureGroups().at(index - 1));
    if (g == nullptr)
        return -1;
    for (quint32 fid : g->fixtureList())
    {
        const int v = liveLevel(fid);
        if (v >= 0)
            return v;
    }
    return -1;
}

bool PMJOverlay::lookFaderInUse(int index) const
{
    ProgrammingManager *pm = programmingManager();
    quint32 pid = pm ? pm->currentPaletteId() : QLCPalette::invalidId();
    QLCPalette *pal = pid != QLCPalette::invalidId() ? m_doc->palette(pid) : nullptr;
    if (!pal)
        return false;
    if (pal->type() == QLCPalette::Color)
        return index >= 1 && index <= 6;
    if (pal->type() == QLCPalette::Dimmer)
        return index == 1;
    return false;
}

ProgrammingManager *PMJOverlay::programmingManager() const
{
    if (!m_programmingManager)
    {
        m_programmingManager = m_app->findChild<ProgrammingManager *>();
        if (m_programmingManager)
        {
            connect(m_programmingManager, &ProgrammingManager::currentPaletteIdChanged,
                    this, [this](quint32) {
                        m_pickups.clear();      // another look: its faders pick up again
                        m_engine->refreshDevice(deviceId);
                    });
        }
    }
    return m_programmingManager;
}

void PMJOverlay::registerDevice()
{
    ControlSurfaceEngine::Device dev;
    dev.id = deviceId;
    dev.maxBrightness = 127;   // 7-bit MIDI velocity, not the engine's 0-15 default

    for (const PmjControl &pc : pmjControls())
    {
        int index = dev.controls.size();
        ControlSurface::Control ctl;
        ctl.kind = pc.kind;
        ctl.name = pc.name;
        ctl.ledId = pc.hasFeedback ? int(pc.channel) : -1;
        dev.controls.append(ctl);

        m_channelToIndex.insert(pc.channel, index);
        if (pc.hasFeedback)
            m_ledChannel.insert(index, pc.channel);
        if (pc.role.isValid())
            dev.roleOf.insert(index, pc.role);
    }

    dev.ledSink = [this](const ControlSurface::Control &control, int level) {
        sendLed(control, level);
    };
    /* One lamp writer per control: a key the show has learned (a GO, a hit,
       the stop on Favorites or a Down key) is lit by the Control Map, never
       sent dark by the board's next refresh (a Grand Master move used to
       blank it). */
    /* This computer's desk's STOP, GO and Back too: the Control Map lights
       them (ControlMap::deskLamps()), with the show's stop's and GO's rules.
       So does it the board's hit keys, the Down row (HitButtons). */
    dev.lampsTakenElsewhere = [this]() {
        QSet<int> taken;
        if (m_universe < 0)
            return taken;
        const QSet<quint32> show = ControlOwners::showControls(m_doc, quint32(m_universe));
        const DeskRecord *desk = m_doc->deskRecord();
        const ControlMap *map = m_doc->controlMap();
        for (auto it = m_ledChannel.constBegin(); it != m_ledChannel.constEnd(); ++it)
            if (show.contains(it.value())
                || (map != nullptr && map->hitKeyOn(quint32(m_universe), it.value()) != nullptr)
                || (desk != nullptr && desk->isDeskControl(quint32(m_universe), it.value()))
                || (desk != nullptr && desk->isDeskJobControl(quint32(m_universe), it.value())))
                taken.insert(it.key());
        return taken;
    };

    /* One lamp rule for the whole board (board Q327, 2026-11-25), at the
       profile's own levels: LIT (127) = a press does something now, BLINK
       = what is selected or running now, DIM (15) = a key with a job and
       nothing to do, dark = no job. The blink is OpenDeck's own (a value
       whose low bits are not 15, kBlinkLevel): the board blinks by itself,
       every lamp in step, and the app sends one message per change. The
       states mean that here: Selected = lit, Active = blinking. */
    dev.levelOf = [](const ControlSurface::Role &role, ControlSurface::State st) {
        Q_UNUSED(role)
        return levelForState(st);
    };
    m_engine->registerDevice(dev);
    m_engine->setStateProvider([this](const ControlSurface::Role &role) {
        return stateFor(role);
    });
}

void PMJOverlay::sendLed(const ControlSurface::Control &control, int level)
{
    if (!control.hasLed())
        return;
    // MidiPlugin::sendFeedBack() takes a DMX-style 0-255 value and scales it
    // down to 7-bit MIDI on the way out (DMX2MIDI, ~x>>1 with 255->127
    // special-cased) — so a MIDI-space level needs doubling here to survive
    // that halving intact.
    if (m_universe < 0)
        return;   // haven't seen real PMJ input yet, so don't know where to send this
    if (m_testStep >= 0 && quint32(control.ledId) == m_testChannel)
        return;   // the lamp test has it
    // The one blink on purpose passes; anything else is snapped steady.
    int snapped = level == kBlinkLevel ? level : snapToSteadyLevel(level);
    uchar dmxValue = uchar(qMin(255, snapped * 2));
    m_doc->inputOutputMap()->sendFeedBack(quint32(m_universe), quint32(control.ledId), dmxValue, QVariant());
}

void PMJOverlay::slotInputValueChanged(quint32 universe, quint32 channel, uchar value, const QString &key)
{
    Q_UNUSED(key)
    // Only the universe patched with the PMJ Black 1 profile is the board.
    // Any other controller sending ch 9 CC 0 (or any note) is not it, and
    // this never moves to another universe on traffic (CS1, F4).
    if (m_universe < 0 || !isPmjUniverse(quint32(m_universe)))
    {
        findKnownUniverse();
        if (m_universe >= 0)
            m_engine->refreshDevice(deviceId);
    }
    if (m_universe >= 0 && int(universe) != m_universe && isPmjUniverse(universe))
    {
        // Two boards on the PMJ Black 1 profile: only the first is heard. Say
        // so once for the second, not nothing.
        if (!m_warnedSecond.contains(int(universe)))
        {
            m_warnedSecond.insert(int(universe));
            m_lastRefusal = tr("A second PMJ Blackout X1 is patched on universe %1: only universe %2 is heard. "
                               "Unpatch one.").arg(universe + 1).arg(m_universe + 1);
            FooterBar::problem(m_app, m_lastRefusal, 10000);
            emit refused(m_lastRefusal);
        }
        return;
    }
    if (m_universe < 0 || int(universe) != m_universe)
        return;

    // Strip any embedded MIDI-channel bits (see midiprotocol.cpp,
    // feedbackToMidi's `channel & 0x0FFF`) before matching against the
    // PMJ's own channel numbers.
    quint32 baseChannel = channel & 0x0FFF;
    auto it = m_channelToIndex.constFind(baseChannel);
    if (it == m_channelToIndex.constEnd())
        it = m_channelToIndex.constFind(channel);
    if (it == m_channelToIndex.constEnd())
        return;   // not a PMJ control

    /* The board's stop: Seq + O held together, in either order (the layout's
       stopChord, DeskRecord's one two-control stop). Heard here as well as by
       the desk's own input, which only listens when a role is set. */
    if (m_doc->deskRecord() != nullptr)
        m_doc->deskRecord()->chordInput(universe, channel, value);

    m_engine->inputReceived(deviceId, it.value(), value);
}

void PMJOverlay::slotRoleActivated(const QString &fromDeviceId, ControlSurface::Role role, uchar value)
{
    if (fromDeviceId != deviceId)
        return;

    InputOutputMap *iom = m_doc->inputOutputMap();

    switch (role.type)
    {
    case ControlSurface::RoleType::Static:
        /* O is a Blackout key: the Blackout key guard's (Q369), held for a
           second in Operate by default. Its release lets go of an arming. */
        if (role.index == ControlSurface::Blackout)
        {
            ControlMap *cm = m_doc->controlMap();
            BlackoutKeyGuard *guard = cm->blackoutGuard();
            /* A board that came back dumps its keys (phase R): an O "pressed"
               in the dump never arms or toggles Blackout. Only a release, then
               a fresh press, counts -- the Control Map's one rule, as Go and
               Back ask it. */
            const quint32 oChannel = roleChannel(CS::Role(CS::RoleType::Static, ControlSurface::Blackout));
            const bool dump = m_universe >= 0 && oChannel != 0xFFFFFFFF
                              && cm->isTriggerDump(quint32(m_universe), oChannel, value, tr("the PMJ's O (Blackout)"));
            if (value > 0 && dump)
                break;
            /* Seq is down: this is the stop chord (DeskRecord::chordInput()
               stopped), not a Blackout. Whatever O had started is let go of. */
            if (value > 0 && m_universe >= 0 && oChannel != 0xFFFFFFFF && m_doc->deskRecord() != nullptr
                && m_doc->deskRecord()->chordPartnerDown(quint32(m_universe), oChannel))
            {
                m_setPending = false;
                guard->release(QStringLiteral("pmj:blackout"));
                break;
            }
            if (value > 0)
            {
                m_blackoutBefore = iom->blackout();
                guard->press(QStringLiteral("pmj:blackout"),
                             m_universe >= 0 ? quint32(m_universe) : 0xFFFFFFFF, tr("O"));
                m_oToggled = iom->blackout() != m_blackoutBefore;
            }
            else
            {
                m_oToggled = false;
                guard->release(QStringLiteral("pmj:blackout"));
            }
        }
        else if (role.index == ControlSurface::Blind)
        {
            /* One rule with the console's Blind button (App::slotControlBlind()):
               a mute in Design, the Blind view in Operate -- never a mute of a
               live show. It acts when Seq is let go, so Seq + O (the stop) is
               never a Blind as well: O pressed meanwhile (or first) is a chord. */
            if (value > 0)
            {
                const quint32 setChannel = roleChannel(CS::Role(CS::RoleType::Static, ControlSurface::Blind));
                const bool chord = m_universe >= 0 && setChannel != 0xFFFFFFFF && m_doc->deskRecord() != nullptr
                                   && m_doc->deskRecord()->chordPartnerDown(quint32(m_universe), setChannel);
                m_setPending = !chord;
                if (chord)
                {
                    /* O was first: whatever its own press did is not part of the stop. */
                    BlackoutKeyGuard *guard = m_doc->controlMap()->blackoutGuard();
                    guard->release(QStringLiteral("pmj:blackout"));
                    if (m_oToggled)
                        iom->setBlackout(m_blackoutBefore);
                    m_oToggled = false;
                }
            }
            else if (m_setPending)
            {
                m_setPending = false;
                m_app->toggleBlind();
            }
        }
        break;

    case ControlSurface::RoleType::Level:
        if (role.index == -1)   // Master fader = Grand Master
        {
            iom->setGrandMasterValue(value);
            break;
        }
        // Per-strip Level(1..10): context-aware on whatever palette is
        // focused in the Look Editor — a Color look maps them to R G B W A
        // U, a Dimmer look maps fader 1 to intensity ("Look-edit mode",
        // docs/design/CONTROL_SURFACE_DESIGN.md P2). Otherwise, "Selection mode": fader
        // N (1-6) is the intensity of the Nth fixture in the programmer
        // selection (Select/Load below) — a control that does nothing
        // observable stays inert either way, per the "only act on what's
        // real" rule applied elsewhere in this overlay.
        // A fader edits a palette or a fixture live: not in Operate (CS1, F5).
        if (refuseInOperate(false))
            break;
        // The page's group rule: fader N is the focused scene's group N.
        if (role.index >= 1 && role.index <= 10 && pageRule(role.index, QStringLiteral("group-intensity")))
        {
            // Q299: a fader that is not a master picks its value up first.
            if (pickedUp(role.index, value, groupLevel(role.index)))
                writeGroupLevel(role.index, value);
            break;
        }
        // Not the Looks page's rule: an attribute is the page's (SurfacePages), else nothing.
        if (!pageRule(role.index, QStringLiteral("look-level")))
            break;
        if (role.index >= 1 && role.index <= 10 && !pickedUp(role.index, value, lookLevel(role.index)))
            break;
        if (role.index >= 1 && role.index <= 10 && faderInUse(role.index) && m_doc->programmer())
        {
            ProgrammingManager *pm = programmingManager();
            quint32 pid = pm->currentPaletteId();
            QLCPalette *pal = m_doc->palette(pid);
            if (pal->type() == QLCPalette::Color)
                m_doc->programmer()->setDesignColorChannel(pid, role.index - 1, value);
            else
                m_doc->programmer()->setDesignDimmerValue(pid, value);
        }
        else if (role.index >= 1 && role.index <= 6 && m_doc->programmer())
        {
            const QList<quint32> sel = m_doc->programmer()->programmerSelection();
            if (role.index - 1 < sel.size())
            {
                quint32 fid = sel.at(role.index - 1);
                Fixture *fxi = m_doc->fixture(fid);
                quint32 ch = fxi ? fxi->channelNumber(QLCChannel::Intensity, QLCChannel::MSB)
                                  : QLCChannel::invalid();
                if (ch != QLCChannel::invalid())
                    m_doc->programmer()->writeChannelLive(fid, ch, value);
            }
        }
        break;

    case ControlSurface::RoleType::Reset:
        // "N-Up": zero out whatever fader N currently controls. Same
        // in-use gate as the Level write path above, so a press on a fader
        // that isn't doing anything right now is a no-op, not a surprise
        // reset of an unrelated channel.
        // On every page, as before pages: it zeroes the open look's channel.
        if (value > 0 && role.index >= 1 && role.index <= 10 && lookFaderInUse(role.index) && m_doc->programmer()
            && !refuseInOperate(false))
        {
            ProgrammingManager *pm = programmingManager();
            quint32 pid = pm->currentPaletteId();
            QLCPalette *pal = m_doc->palette(pid);
            if (pal->type() == QLCPalette::Color)
                m_doc->programmer()->setDesignColorChannel(pid, role.index - 1, 0);
            else
                m_doc->programmer()->setDesignDimmerValue(pid, 0);
        }
        break;

    case ControlSurface::RoleType::Page:
        // The page set's key: SurfacePages has the page; its pageChanged() relights.
        if (value > 0 && m_universe >= 0)
            m_doc->controlMap()->surfacePages()->pressKey(quint32(m_universe), pageKeyChannel(role.index));
        break;

    case ControlSurface::RoleType::Param:
        /* The encoders are the page's (Looks: pan, tilt, hue, saturation;
           Fix Cont: pan, tilt, zoom, focus): SurfacePages turns them on the
           Workbench's target, EncoderBank's path. In Operate they edit
           nothing, and say so. */
        refuseInOperate(true);
        break;

    case ControlSurface::RoleType::Select:
        // Toggle strip N's target fixture into/out of the programmer
        // selection — builds a multi-select ("select 1 thru 5"), confirmed
        // with Branson. Not yet paged past 10 targets (see
        // docs/design/CONTROL_SURFACE_DESIGN.md P2) — a scene with more only exposes the
        // first 10 for now.
        if (value > 0 && role.index >= 1 && role.index <= 10 && m_doc->programmer())
        {
            const QList<quint32> targets = sceneTargetFixtures();
            if (role.index - 1 < targets.size())
            {
                quint32 fid = targets.at(role.index - 1);
                // A command half typed: the light goes in its line (UX-92).
                BoardTransport::StripItem light;
                light.light = fid;
                BoardTransport *bt = m_doc->controlMap() != nullptr ? m_doc->controlMap()->transport() : nullptr;
                if (bt != nullptr && bt->typeItem(light, tr("PMJ")))
                    break;
                QList<quint32> sel = m_doc->programmer()->programmerSelection();
                if (sel.contains(fid))
                    sel.removeAll(fid);
                else
                    sel.append(fid);
                m_doc->programmer()->setProgrammerSelection(sel);
            }
        }
        break;

    case ControlSurface::RoleType::Load:
        // Jump straight to just strip N's target, replacing the selection —
        // the Role's own doc comment ("load item N into the programmer").
        if (value > 0 && role.index >= 1 && role.index <= 10 && m_doc->programmer())
        {
            const QList<quint32> targets = sceneTargetFixtures();
            if (role.index - 1 < targets.size())
                m_doc->programmer()->setProgrammerSelection(
                    QList<quint32>{ targets.at(role.index - 1) });
        }
        break;

    case ControlSurface::RoleType::Transport:
        /* Go and Back: the Run tab's own GO and Back (one run path, the
           double-GO guard; in Design what the Run tab's GO does there).
           Not when the show has learned a trigger on the key: the Control
           Map fires that, and a second GO here would be held. Left, Right
           and the page arrows have no job yet. */
        if (role.index == ControlSurface::Go || role.index == ControlSurface::Back)
        {
            const bool go = role.index == ControlSurface::Go;
            const quint32 channel = go ? goChannel() : backChannel();
            /* A board that came back dumps its keys (phase R): the Control
               Map's one rule, as a VC button and the desk's GO ask it. */
            ControlMap *cm = m_doc->controlMap();
            const bool dump = m_universe >= 0 && cm != nullptr
                              && cm->isTriggerDump(quint32(m_universe), channel, value,
                                                   go ? tr("the PMJ's Go") : tr("the PMJ's Back"));
            // One press, the edge from 0: a held key resending is the one press.
            if (value == 0)
            {
                m_transportDown.remove(role.index);
                break;
            }
            if (m_transportDown.contains(role.index))
                break;
            m_transportDown.insert(role.index);
            if (dump)
                break;
            if (go && !showOwns(goChannel()))
                CueRunner::runTabCommand(m_doc, ShowControl::Go);
            else if (!go && !showOwns(backChannel()))
                CueRunner::runTabCommand(m_doc, ShowControl::Back);
        }
        break;

    default:
        break;
    }
}

bool PMJOverlay::showOwns(quint32 channel) const
{
    return m_universe >= 0
           && ControlOwners::showControls(m_doc, quint32(m_universe)).contains(channel);
}

void PMJOverlay::scheduleTransportLamps()
{
    if (m_transportQueued)
        return;
    m_transportQueued = true;
    QTimer::singleShot(0, this, [this]() {
        m_transportQueued = false;
        if (m_engine.isNull())
            return;
        // Only a change of Go's or Back's lamp repaints the board: a chase
        // stepping starts and stops functions many times a second.
        const int now = int(stateFor(ControlSurface::Role(ControlSurface::RoleType::Transport, ControlSurface::Go)))
                        | (int(stateFor(ControlSurface::Role(ControlSurface::RoleType::Transport,
                                                             ControlSurface::Back))) << 4);
        if (now == m_transportLamps)
            return;
        m_transportLamps = now;
        m_engine->refreshDevice(deviceId);
    });
}

void PMJOverlay::slotBlackoutChanged(bool state)
{
    Q_UNUSED(state)
    m_engine->refreshDevice(deviceId);
}

void PMJOverlay::slotOutputInhibitedChanged(bool state)
{
    Q_UNUSED(state)
    m_engine->refreshDevice(deviceId);
}

void PMJOverlay::slotGrandMasterValueChanged(uchar value)
{
    Q_UNUSED(value)
    m_engine->refreshDevice(deviceId);
}

ControlSurface::State PMJOverlay::stateFor(const ControlSurface::Role &role) const
{
    /* The board's lamp rule (levelForState()): Selected = LIT, a press does
       something now; Active = BLINK, what is selected or running now; Valid
       = DIM, a job with nothing to do; Empty = dark, no job. The help's
       "What the lamps mean" and the Control surfaces hub say the same. */
    using St = ControlSurface::State;
    InputOutputMap *iom = m_doc->inputOutputMap();

    switch (role.type)
    {
    // O and Set always do something: lit, blinking while Blackout / Blind is on.
    case ControlSurface::RoleType::Static:
        if (role.index == ControlSurface::Blackout)
            return iom->blackout() ? St::Active : St::Selected;
        if (role.index == ControlSurface::Blind)
            return iom->outputInhibited() ? St::Active : St::Selected;
        return St::Empty;   // Favorites/Tap: unbound this slice

    // The mode buttons: the page in use blinks (Looks until another is
    // pressed: SurfacePages), every other page with jobs is lit (a press
    // switches to it), a page with no jobs yet is dim. The help and the
    // Control surfaces hub say so (control-surfaces.md, "What the lamps mean").
    case ControlSurface::RoleType::Page:
    {
        SurfacePages *pages = m_doc->controlMap()->surfacePages();
        const bool found = m_universe >= 0 && pages->pageSet(quint32(m_universe)).isValid();
        // Not found yet: the set's first page (Looks), the one the faders use.
        const PageSet set = found ? pages->pageSet(quint32(m_universe)) : PageSet::defaultFor(deviceId);
        const int on = found ? pages->page(quint32(m_universe)) : 0;
        const quint32 mine = pageKeyChannel(role.index);
        const quint32 key = on >= 0 && on < set.pages().size() ? set.pages().at(on).key : 0xFFFFFFFF;
        if (key == mine)
            return St::Active;
        for (const PageSet::Page &p : set.pages())
            if (p.key == mine)
            {
                // A page with no jobs yet (Effects, Macros): its key dim, the map says "coming".
                bool empty = true;
                for (const PageSet::Binding &b : p.controls)
                    empty = empty && b.param == QLatin1String("none");
                return empty ? St::Valid : St::Selected;
            }
        return St::Empty;
    }

    // Go and Back: lit when the Run tab's GO / Back would do something
    // (the rule its buttons are enabled on), dim when there is a list but
    // nothing to GO or go back to, dark with no cue list at all.
    case ControlSurface::RoleType::Transport:
    {
        if (role.index != ControlSurface::Go && role.index != ControlSurface::Back)
            return St::Empty;
        const Chaser *ch = CueRunner::runTabChaser(m_doc);
        if (ch == nullptr)
            return St::Empty;
        const bool can = role.index == ControlSurface::Go ? CueRunner::canGo(m_doc, ch)
                                                          : CueRunner::canBack(ch);
        return can ? St::Selected : St::Valid;
    }

    // The encoders have no LED.
    case ControlSurface::RoleType::Param:
        return St::Empty;

    // Select/Load(1-10): lit when strip N has a fixture of the scene open in
    // Build (a press selects it), blinking while that fixture is selected;
    // dark with no scene open or past its last fixture.
    case ControlSurface::RoleType::Select:
    case ControlSurface::RoleType::Load:
    {
        if (role.index < 1 || role.index > 10)
            return St::Empty;
        const QList<quint32> targets = sceneTargetFixtures();
        if (role.index - 1 >= targets.size())
            return St::Empty;
        if (!m_doc->programmer())
            return St::Selected;
        quint32 fid = targets.at(role.index - 1);
        return m_doc->programmer()->programmerSelection().contains(fid) ? St::Active : St::Selected;
    }

    // "N-Up": lit whenever fader N actually controls something on the
    // focused palette right now (a press zeroes it) -- the same rule the
    // Level/Reset write paths gate on (faderInUse()).
    case ControlSurface::RoleType::Reset:
        return lookFaderInUse(role.index) ? St::Selected : St::Empty;

    default:
        return St::Empty;
    }
}

quint32 PMJOverlay::pageKeyChannel(int index)
{
    for (const PmjControl &pc : pmjControls())
        if (pc.role.type == ControlSurface::RoleType::Page && pc.role.index == index)
            return pc.channel;
    return 0xFFFFFFFF;
}

void PMJOverlay::writeGroupLevel(int index, uchar value)
{
    // The Groups page (Q335 a): fader N is the intensity of the focused
    // scene's group N, every member live as selection mode writes one.
    ProgrammingManager *pm = programmingManager();
    ProgrammerController *pc = m_doc->programmer();
    const quint32 sceneId = pm != nullptr ? pm->currentSceneId() : Function::invalidId();
    Scene *scene = sceneId != Function::invalidId() ? qobject_cast<Scene *>(m_doc->function(sceneId)) : nullptr;
    if (scene == nullptr || pc == nullptr || index < 1 || index > scene->fixtureGroups().size())
        return;
    FixtureGroup *g = m_doc->fixtureGroup(scene->fixtureGroups().at(index - 1));
    if (g == nullptr)
        return;
    for (quint32 fid : g->fixtureList())
    {
        Fixture *fxi = m_doc->fixture(fid);
        const quint32 ch = fxi != nullptr ? fxi->channelNumber(QLCChannel::Intensity, QLCChannel::MSB)
                                          : QLCChannel::invalid();
        if (ch != QLCChannel::invalid())
            pc->writeChannelLive(fid, ch, value);
    }
}
