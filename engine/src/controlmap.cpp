/*
  Q Light Controller Plus
  controlmap.cpp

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
#include <QXmlStreamWriter>
#include <QKeySequence>
#include <QTimer>
#include <QPointer>
#include <QMap>
#include <QDebug>
#include <climits>
#include <algorithm>

#include "outputrulekeeper.h"
#include "showtreecontroller.h"
#include "qlcinputprofile.h"
#include "qlcinputchannel.h"
#include "inputoutputmap.h"
#include "functionparent.h"
#include "showcontrol.h"
#include "mastertimer.h"
#include "controlmap.h"
#include "p1mscreen.h"
#include "boardtransport.h"
#include "surfacelamps.h"
#include "surfacelayout.h"
#include "surfacesetup.h"
#include "surfaceboardlog.h"
#include "deskrecord.h"
#include "encoderbank.h"
#include "surfacepages.h"
#include "blackoutkeyguard.h"
#include "editlive.h"
#include "layerrides.h"
#include "inputpatch.h"
#include "universe.h"
#include "qlcioplugin.h"
#include "function.h"
#include "chaser.h"
#include "effectscriptrunner.h"
#include "programmercontroller.h"
#include "gamepadrole.h"
#include "padrun.h"
#include "speedmasters.h"
#include "fixturegroup.h"
#include "outputlayer.h"
#include "doc.h"

#define KXMLTrigger QStringLiteral("Trigger")
#define KXMLBoardJob QStringLiteral("BoardJob")
#define KXMLBoardBank QStringLiteral("BoardBank")
#define KXMLBoardFirst QStringLiteral("First")
#define KXMLBoardProfile QStringLiteral("Profile")
#define KXMLUniverse QStringLiteral("Universe")
#define KXMLChannel QStringLiteral("Channel")
#define KXMLTarget QStringLiteral("Target")
#define KXMLID QStringLiteral("ID")
#define KXMLSpotterId QStringLiteral("SpotterId")
#define KXMLMode QStringLiteral("Mode")
#define KXMLKey QStringLiteral("Key")
#define KXMLPad QStringLiteral("Pad")
#define KXMLPadRt QStringLiteral("RT")
#define KXMLRunList QStringLiteral("RunList")
#define KXMLLights QStringLiteral("Lights")
#define KXMLShiftStop QStringLiteral("ShiftStop")
#define KXMLShiftRelease QStringLiteral("ShiftRelease")
#define KXMLStopGuard QStringLiteral("StopGuard")
#define KXMLStopGuardBoard QStringLiteral("Board")
#define KXMLStopGuardShift QStringLiteral("Shift")
#define KXMLScope QStringLiteral("Scope")
#define KXMLScopeOf QStringLiteral("ScopeOf")
#define KXMLScopeKey QStringLiteral("ScopeKey")
#define KXMLScopeAnchor QStringLiteral("ScopeAnchor")
#define KXMLScopeScheme QStringLiteral("ScopeScheme")
#define KXMLScopeHeld QStringLiteral("ScopeHeld")

namespace
{
/* The MIDI plugin's channel numbering (plugins/midi/src/common/midiprotocol.h):
   each MIDI channel has 4096 input channels, CCs at 0, notes at 128. */
const quint32 kMidiChannelSpan = 4096;
const quint32 kNoteOffset = 128;
const quint32 kNoteAftertouch = 256;
const quint32 kProgramChange = 384;

QString noteName(quint32 note)
{
    static const char *names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return QStringLiteral("%1%2").arg(QLatin1String(names[note % 12])).arg(int(note / 12) - 1);
}
}

ControlMap::ControlMap(Doc *doc)
    : QObject(doc)
    , m_doc(doc)
{
    Q_ASSERT(doc != nullptr);
    m_encoderBank = new EncoderBank(doc);
    /* A device coming back is heard always, not only while something is
       bound here: a VC button asks isTriggerDump() too (phase R). */
    if (InputOutputMap *iom = m_doc->inputOutputMap())
    {
        connect(iom, &InputOutputMap::inputDeviceConnected, this, &ControlMap::slotInputDeviceBack);
        // A controller's setup gave the board's lights back: ours again.
        /* Only that board's: another board's lights are left as they are (the
           PMJ's lamp test repainted the APC40's, virtual bench 2026-11-27). */
        connect(iom, &InputOutputMap::boardLampsReleased, this, [this](quint32 universe) {
            sendLamps(true, universe);
            if (m_transport != nullptr)
                m_transport->resend(universe);      // the strips' and transport's own lights too
        });
        connect(iom, &InputOutputMap::inputDeviceDisconnected, this, [this](quint32 universe) {
            m_backAt.remove(universe);      // gone: no dump to wait for yet
            dropTouches(universe);          // a hand on a fader of a board that went: none now
            dropChordKeys(universe);        // its held chord keys' releases will not come
        });
        connect(iom, &InputOutputMap::inputDeviceConnected, this, [this](quint32 universe) { dropChordKeys(universe); });
        // Another board (or none) on the universe: no touch of the old one is held.
        connect(iom, &InputOutputMap::inputPatchChanged, this, [this](quint32 universe) {
            dropTouches(universe);
            repatchPadControls(universe);
            if (migrateP1mKeys(universe))
                changed(true);
        });
        /* A HID profile set later can make a patched universe a pad's: its
           controls are refused from then on, as on a patch (review 3). */
        connect(iom, &InputOutputMap::profileChanged, this, [this](quint32 universe) {
            repatchPadControls(universe);
        });
    }
    m_encoderBank->setParent(this);
    m_surfacePages = new SurfacePages(doc);
    m_surfacePages->setParent(this);
    m_transport = new BoardTransport(doc, this);
    /* The P1-M's Spotters page (H5): its words on the screen; after a write
       the panels' lights are sent again (a write may reset them). */
    m_p1mScreen = new P1mScreen(doc, this);
    connect(m_p1mScreen, &P1mScreen::written, this, [this](quint32 universe) {
        // Every light of that board, not only the spotters' (Blackout, Blind, the strips).
        sendLamps(true, universe);
        if (m_transport != nullptr)
            m_transport->resend(universe);
    });
    m_editLive = new EditLive(doc, m_surfacePages, this);
    m_layerRides = new LayerRides(doc, m_editLive, this);
    // A ride moved, dropped or stored: the boards' motors, names and lamps follow.
    connect(m_layerRides, &LayerRides::changed, m_transport, &BoardTransport::queueRefresh);
    connect(m_layerRides, &LayerRides::dropped, m_transport, &BoardTransport::ridesDropped);
    /* Every board key's Blackout (Q369): held where the guard says. What
       this map's own keys toggled is said as a fire; any toggle lights. */
    m_blackoutGuard = new BlackoutKeyGuard(doc, this);
    connect(m_blackoutGuard, &BlackoutKeyGuard::toggled, this, [this](bool on) {
        if (m_blackoutGuard->lastSource().startsWith(QLatin1String("map:")))
            emit fired(on ? tr("Blackout on") : tr("Blackout off"));
        slotLampsMayHaveChanged();
    });
    // The show's encoder bank on a board rests that board's pages.
    connect(m_encoderBank, &EncoderBank::deviceChanged, m_surfacePages, &SurfacePages::rescan);
    // A function deleted takes its binding with it.
    connect(m_doc, &Doc::functionRemoved, this, &ControlMap::slotFunctionRemoved);
    // Where a key may fire follows the mode and the show's cue lists.
    connect(m_doc, &Doc::modeChanged, this, &ControlMap::armingChanged);
    // A hit fired in Design, another cue in preview: the hits' keys' lights.
    if (m_doc->showTree() != nullptr)
    {
        connect(m_doc->showTree(), &ShowTreeController::previewChanged, this, &ControlMap::slotLampsMayHaveChanged);
        connect(m_doc->showTree(), &ShowTreeController::previewChanged, this, &ControlMap::slotPreviewChanged);
    }
    // A chord key held across Design and Operate: its release may go elsewhere (a page's).
    connect(m_doc, &Doc::modeChanged, this, [this]() { dropChordKeys(UINT_MAX); });
    if (m_doc->showTree() != nullptr)
        connect(m_doc->showTree(), &ShowTreeController::hitArmingChanged, this, &ControlMap::armingChanged);
    // What may fire is what a light says (CS3): the same answer, shown.
    connect(this, &ControlMap::armingChanged, this, &ControlMap::slotLampsMayHaveChanged);
    /* A tree edit can change what a press would do (every cue of a list
       cut for the rehearsal, a cue deleted): the lights follow, through
       the same one-pass-per-turn queue (a show loading edits the tree
       thousands of times). */
    if (m_doc->showTree() != nullptr)
    {
        connect(m_doc->showTree(), &ShowTreeController::changed, this,
                &ControlMap::slotLampsMayHaveChanged);
        // The Update Cue key is Replay alone: lit while a cue is picked.
        connect(m_doc->showTree(), &ShowTreeController::editedCueChanged, this,
                &ControlMap::slotLampsMayHaveChanged);
        // A trigger's place deleted: widened, as a scoped hit is.
        connect(m_doc->showTree(), &ShowTreeController::changed, this, &ControlMap::slotTreeChanged);
    }
    // A show loaded: its tree and its triggers are both there now.
    connect(m_doc, &Doc::loaded, this, &ControlMap::resolveSpotterPlaces);
    connect(m_doc, &Doc::loaded, this, [this]() {
        if (m_doc->showTree() != nullptr)
            m_stampSeen = m_doc->showTree()->undoStamp();
        fixPlaces();
    });
    /* The board jobs' lights (Q355) follow what they show: Blackout and
       Blind, Edit Live's trims, the selection. Through the one queue. */
    if (InputOutputMap *iom = m_doc->inputOutputMap())
    {
        connect(iom, &InputOutputMap::blackoutChanged, this, &ControlMap::slotLampsMayHaveChanged);
        connect(iom, &InputOutputMap::outputInhibitedChanged, this, &ControlMap::slotLampsMayHaveChanged);
    }
    connect(m_editLive, &EditLive::changed, this, &ControlMap::slotLampsMayHaveChanged);
    if (m_doc->programmer() != nullptr)
        connect(m_doc->programmer(), &ProgrammerController::programmerSelectionChanged, this,
                &ControlMap::slotLampsMayHaveChanged);
}

ControlMap::~ControlMap()
{
    delete m_flashLayer;
}

/*****************************************************************************
 * Bindings
 *****************************************************************************/

const ControlMap::Binding *ControlMap::binding(const Target &target) const
{
    // A hit may be on the game pad's RT and on a board control (Q440): the board's is the one.
    const Binding *pad = nullptr;
    for (const Binding &b : m_bindings)
    {
        if (b.target != target)
            continue;
        if (!isPad(b))
            return &b;
        pad = &b;
    }
    return pad;
}

const ControlMap::Binding *ControlMap::bindingIn(const Target &target, bool onPad) const
{
    for (const Binding &b : m_bindings)
        if (b.target == target && isPad(b) == onPad)
            return &b;
    return nullptr;
}

const ControlMap::Binding *ControlMap::bindingOn(quint32 universe, quint32 channel) const
{
    Binding b;
    if (!pick(key(universe, channel), &b, false))
        return nullptr;
    if (b.desk)
        return deskJobAt(key(universe, channel));      // this computer's console job
    return bindingIn(b.target, universe == PadUniverse);
}

QList<ControlMap::Binding> ControlMap::bindingsOn(quint32 universe, quint32 channel) const
{
    QList<Binding> out;
    for (int i : m_byControl.value(key(universe, channel)))
        out << m_bindings.at(i);
    return out;
}

const ControlMap::Binding *ControlMap::stopOn(quint64 k) const
{
    for (int i : m_byControl.value(k))
        if (m_bindings.at(i).target.type == EmergencyStopTarget)
            return &m_bindings.at(i);
    return nullptr;
}

void ControlMap::setBinding(const Binding &in, bool stepThrough)
{
    if (!in.target.isValid() || in.universe == 0xFFFFFFFF || in.channel == 0xFFFFFFFF)
        return;
    /* The pad's RT takes a hit and nothing else (Q439): a cue, a list's
       GO, a scene or the stop there would skip the pad's arm and safety. */
    if (isPad(in) && (in.channel != PadRtChannel || !padMayFire(in.target)))
    {
        qWarning() << Q_FUNC_INFO << "the pad's RT takes a hit only";
        return;
    }
    Binding b = in;
    if (isPad(b))
        b.mode = Toggle;        // RT acts one way (PadRun): a pull starts it, the next lets it go
    // The emergency stop is everywhere, always (CONTROL_SCOPES §6); so is
    // a console job (Q355, Q424), which acts on the console, not on a place.
    // A job about the show (Flash a group) may have one.
    if (b.target.type == EmergencyStopTarget || (isJobType(b.target.type) && !jobMayHavePlace(b.target.type)))
        b.place = Place();
    // A job acts one way only (modesFor()).
    if (isJobType(b.target.type) && !modesFor(b.target.type).contains(b.mode))
        b.mode = modesFor(b.target.type).first();
    /* A group's level fader is its group master: the group gets one, at
       full, where the group is now (a level left from a master used before
       would move it: no jump on giving the job). */
    if (b.target.type == GroupLevelTarget)
        if (FixtureGroup *g = m_doc->fixtureGroup(b.target.id))
            if (!g->hasMaster())
            {
                g->setMasterLevel(UCHAR_MAX);
                g->setMaster(true);
            }
    if (b.place.scope != Everywhere && b.place.scope != NewerPlace && b.place.id == 0xFFFFFFFF)
        b.place = Place();
    if (b.place.scope != SectionPlace && b.place.scope != NewerPlace)
        b.place.song.clear();
    /* A show list's GO or Back never steps through with anything (Q423):
       asked to, it replaces what is at its place, as a plain Learn does. */
    if (stepThrough)
        for (int i : m_byControl.value(key(b.universe, b.channel)))
        {
            const Binding &e = m_bindings.at(i);
            if (e.target != b.target && e.place == b.place && (isGoOrBack(e.target.type) || isGoOrBack(b.target.type)))
                stepThrough = false;
        }
    if (m_bindings.contains(b))
        return;         // already so
    /* A hit on RT and on a board control (Q440) works in one place: the one
       just set is both's. The other control must have room there (no other
       trigger at that place, no GO in the way): else nothing changes, said. */
    if (b.target.type == HitTarget)
    {
        const QString why = partnerPlaceRefusal(b);
        if (!why.isEmpty())
        {
            emit blocked(why);
            return;
        }
        for (Binding &o : m_bindings)
            if (o.target == b.target && isPad(o) != isPad(b) && o.place != b.place)
                o.place = b.place;
    }
    // Set by hand: what fixPlaces() said about its old place is over.
    m_widened.remove(targetKey(b.target));
    m_heldSongs.remove(targetKey(b.target));
    m_songCues.remove(targetKey(b.target));
    QList<QPair<quint32, quint32>> left;        // controls a replaced binding leaves
    for (int i = m_bindings.count() - 1; i >= 0; --i)
    {
        const Binding &e = m_bindings.at(i);
        const bool sameControl = e.universe == b.universe && e.channel == b.channel;
        const bool stop = e.target.type == EmergencyStopTarget || b.target.type == EmergencyStopTarget;
        // A hit's RT binding and its board binding live side by side (Q440): each replaces its own kind.
        if ((e.target == b.target && isPad(e) == isPad(b))
            || (sameControl && (stop || (!stepThrough && e.place == b.place))))
        {
            if (!sameControl)
                left << qMakePair(e.universe, e.channel);
            m_bindings.removeAt(i);
        }
    }
    if (b.target.type == EmergencyStopTarget)
    {
        m_estopFlagged.clear();
        m_stopExtra.clear();        // learned anew: a newer build's settings were the old stop's
    }
    m_bindings.append(b);
    changed(true);
    // Its old control goes dark (or shows what is left there).
    for (const QPair<quint32, quint32> &c : std::as_const(left))
        sendControlLamp(c.first, c.second, true);
    sendControlLamp(b.universe, b.channel, true);
}

QString ControlMap::placeConflict(const Binding &at, const Place &place) const
{
    for (int i : m_byControl.value(key(at.universe, at.channel)))
    {
        const Binding &e = m_bindings.at(i);
        if (e.target == at.target)
            continue;
        if (goShadows(e.target, e.place, at.target, place))
            return goRuleText(e);
        if (e.place == place)
            return tr("%1 is already on %2 %3, so %4 can't work there too: pick another place, or move "
                      "that one first.")
                .arg(targetName(e.target), controlName(at.universe, at.channel), placeName(place),
                     targetName(at.target));
        if (goShadows(at.target, place, e.target, e.place))
        {
            Binding moved = at;
            moved.place = place;
            return goRuleText(moved);
        }
    }
    return QString();
}

QString ControlMap::partnerPlaceRefusal(const Binding &b) const
{
    if (b.target.type != HitTarget)
        return QString();
    const Binding *p = bindingIn(b.target, !isPad(b));
    if (p == nullptr || p->place == b.place)
        return QString();
    const QString why = placeConflict(*p, b.place);
    if (why.isEmpty())
        return why;
    return tr("%1 is also on %2 and works in one place for both: %3")
        .arg(targetName(b.target), controlName(p->universe, p->channel), why);
}

bool ControlMap::removeBinding(const Target &target)
{
    // All of them: a hit on RT and on a board control loses both.
    bool any = false;
    while (removeBindingIn(target, false) || removeBindingIn(target, true))
        any = true;
    return any;
}

bool ControlMap::removeBindingIn(const Target &target, bool onPad)
{
    for (int i = 0; i < m_bindings.count(); ++i)
    {
        if (m_bindings.at(i).target != target || isPad(m_bindings.at(i)) != onPad)
            continue;
        const Binding gone = m_bindings.at(i);
        // A control held down keeps what it pressed: its release still lets go.
        if (target.type == EmergencyStopTarget)
        {
            m_estopFlagged.clear();
            m_stopExtra.clear();
        }
        m_bindings.removeAt(i);
        // The hit's other control (Q440) still has its place's notes.
        if (binding(target) == nullptr)
        {
            m_widened.remove(targetKey(target));
            m_heldSongs.remove(targetKey(target));
            m_songCues.remove(targetKey(target));
        }
        changed(true);
        // Dark, or what another binding on the control says now.
        sendControlLamp(gone.universe, gone.channel, true);
        return true;
    }
    return false;
}

bool ControlMap::setPlace(const Target &target, const Place &place)
{
    const Binding *b = binding(target);
    if (b == nullptr || target.type == EmergencyStopTarget)
        return false;
    if (b->place == place)
        return true;
    // A newer version's place is only ever kept, never chosen: what it
    // was cannot be written back from here.
    if (place.scope == NewerPlace)
        return false;
    // Another trigger on this control at that place: refused, never
    // replaced (Learn refuses it too, Q296/Q297). isPlaceTaken() says so.
    if (isPlaceTaken(*b, place))
        return false;
    // A show list's GO on the control would be shadowed (Q423): placeRefusal() names it.
    if (!placeRefusal(target, place).isEmpty())
        return false;
    // A hit on RT and on a board control (Q440) moves as one: the other control needs room there too.
    if (b->target.type == HitTarget)
    {
        Binding moved = *b;
        moved.place = place;
        if (!partnerPlaceRefusal(moved).isEmpty())
            return false;
    }
    Binding moved = *b;
    moved.place = place;
    setBinding(moved);
    return true;
}

bool ControlMap::isPlaceTaken(const Binding &b, const Place &place) const
{
    for (const Binding &e : bindingsOn(b.universe, b.channel))
        if (e.target != b.target && e.place == place)
            return true;
    return false;
}

bool ControlMap::setMode(const Target &target, Mode mode)
{
    // The board's binding takes the mode; a hit on RT alone: RT acts one way.
    const bool both = bindingIn(target, false) != nullptr;
    for (Binding &b : m_bindings)
    {
        if (b.target != target || (both && isPad(b)))
            continue;
        // The pad's RT acts one way: a pull starts the hit, the next lets it go (PadRun).
        if (isPad(b))
            return mode == Toggle;
        if (b.mode != mode)
        {
            b.mode = mode;
            changed(true);
            // A Stop-only control on something idle does nothing: dark.
            sendLamps(false);
            emit lampsChanged();
        }
        return true;
    }
    return false;
}

bool ControlMap::removeKeptTrigger(int index)
{
    if (index < 0 || index >= m_kept.count())
        return false;
    m_kept.removeAt(index);
    changed(true);
    return true;
}

void ControlMap::removeAll()
{
    if (m_bindings.isEmpty() && m_kept.isEmpty())
        return;
    m_kept.clear();
    for (const Binding &b : std::as_const(m_bindings))
        darkenLamp(b);
    m_bindings.clear();
    m_step.clear();
    m_estopFlagged.clear();
    m_widened.clear();
    m_heldSongs.clear();
    m_songCues.clear();
    // Controls held keep what they pressed: their releases still let go.
    changed(true);
}

void ControlMap::reset()
{
    m_encoderBank->reset();
    m_surfacePages->reset();
    m_blinking.clear();
    m_blinkLeft = 0;
    m_blinkRunning = false;
    /* The desk goes dark with the show (review finding 2). Without this a
       File > New left every learned control lit as the last show had it,
       and nothing was left to correct it with: the bindings and the record
       of what was sent both go here. A show loaded next sends its own
       lights (loadXML -> resendFeedback). */
    for (const Binding &b : std::as_const(m_bindings))
        darkenLamp(b);
    m_lampSent.clear();
    m_dimWhenReady = true;
    m_shiftStopBoards.clear();
    m_shiftRelease = GuardAuto;
    // A Flash held, a Shift held and the faders' places: the new show's own.
    for (quint32 g : QSet<quint32>(m_flashHeld))
        flashGroup(g, false);
    m_blackoutGuard->reset();       // a key arming as the show went: never fires into the next
    m_shiftDown.clear();
    m_pickups.clear();
    m_pickupJob.clear();
    // The board's touches, what it placed and its bank are the old show's.
    m_faderTouched.clear();
    m_touchSeen.clear();
    m_placed.clear();
    m_placedBy.clear();
    m_boardBank.clear();
    m_transport->reset();
    m_effectSize = 255;
    if (m_doc->effectScriptRunner() != nullptr)
        m_doc->effectScriptRunner()->setSizeMaster(1.0f);
    const bool had = !m_bindings.isEmpty() || !m_kept.isEmpty() || m_listening || !m_down.isEmpty();
    m_bindings.clear();
    m_step.clear();
    m_down.clear();
    m_fired.clear();
    m_pressed.clear();
    m_swallow.clear();
    m_swallowAt.clear();
    m_swallowSeen.clear();
    m_estopHeld.clear();
    m_estopFlagged.clear();
    m_blockedHeld.clear();
    m_heldStarted.clear();
    m_listening = false;
    m_learnBind = false;
    m_learnButton = false;
    m_pending = false;
    const bool hadList = m_runTabList != 0xFFFFFFFF;
    m_runTabList = 0xFFFFFFFF;
    m_selected.clear();
    m_selectedSongs.clear();
    m_kept.clear();
    m_stopExtra.clear();
    m_heldSongs.clear();
    m_songCues.clear();
    m_widened.clear();
    m_placeHomes.clear();
    if (had)
        changed(false);
    if (hadList)
        emit runTabListChanged(m_runTabList);
}

void ControlMap::changed(bool modified)
{
    rebuild();
    rememberPlaces();
    updateConnections();
    if (modified)
        m_doc->setModified();
    emit bindingsChanged();
}

void ControlMap::rebuild()
{
    m_byControl.clear();
    m_keyBindings = 0;
    m_guardedJobs = 0;
    m_faderJobs = 0;
    for (int i = 0; i < m_bindings.count(); ++i)
    {
        m_byControl[key(m_bindings.at(i).universe, m_bindings.at(i).channel)] << i;
        if (isKey(m_bindings.at(i)))
            ++m_keyBindings;
        if (isGuardedJob(m_bindings.at(i).target.type))
            ++m_guardedJobs;
        if (isFaderJob(m_bindings.at(i).target.type))
            ++m_faderJobs;
    }
    // This computer's console jobs (Q431) are heard the same way: Shift, a touch.
    for (const Binding &b : std::as_const(m_deskLamps))
    {
        if (!isJobType(b.target.type))
            continue;
        if (isGuardedJob(b.target.type))
            ++m_guardedJobs;
        if (isFaderJob(b.target.type))
            ++m_faderJobs;
    }
    if (m_guardedJobs == 0)
        m_shiftDown.clear();
    notePadControls();
    /* The Effect size fader's job taken off (Q355 review): nothing would be
       left to bring the effects back, and nothing on the screen says they
       are smaller. They go back as made. */
    bool sizeBound = false;
    for (const Binding &b : std::as_const(m_bindings))
        sizeBound = sizeBound || b.target.type == EffectSizeTarget;
    for (const Binding &b : std::as_const(m_deskLamps))
        sizeBound = sizeBound || b.target.type == EffectSizeTarget;
    if (!sizeBound && m_effectSize != 255)
    {
        m_effectSize = 255;
        if (m_doc->effectScriptRunner() != nullptr)
            m_doc->effectScriptRunner()->setSizeMaster(1.0f);
    }
}

void ControlMap::updateConnections()
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    if (iom == nullptr)
        return;

    // Input: only while there is something to hear it for.
    // A control still held (its binding removed meanwhile) keeps its release coming.
    bool deskJobs = false;
    for (const Binding &b : std::as_const(m_deskLamps))
        deskJobs = deskJobs || isJobType(b.target.type);
    const bool wantInput = m_listening || !m_bindings.isEmpty() || !m_down.isEmpty() || deskJobs;
    if (wantInput != m_inputConnected)
    {
        if (wantInput)
        {
            connect(iom, &InputOutputMap::inputValueChanged, this, &ControlMap::handleInput);
            connect(iom, &InputOutputMap::inputDeviceConnected, this, &ControlMap::slotInputDeviceChanged);
            connect(iom, &InputOutputMap::inputDeviceDisconnected, this, &ControlMap::slotInputDeviceChanged);
        }
        else
        {
            disconnect(iom, &InputOutputMap::inputValueChanged, this, &ControlMap::handleInput);
            disconnect(iom, &InputOutputMap::inputDeviceConnected, this, &ControlMap::slotInputDeviceChanged);
            disconnect(iom, &InputOutputMap::inputDeviceDisconnected, this, &ControlMap::slotInputDeviceChanged);
        }
        m_inputConnected = wantInput;
    }
    /* A device back (or its profile changed) gets every light again: the
       bindings' and the desk's (whose controls this map lights too). */
    const bool wantResend = wantInput || !m_deskLamps.isEmpty();
    if (wantResend != m_deviceResendConnected)
    {
        if (wantResend)
        {
            connect(iom, &InputOutputMap::inputDeviceConnected, this, &ControlMap::slotInputDeviceConnected);
            connect(iom, &InputOutputMap::profileChanged, this, &ControlMap::slotInputDeviceConnected);
        }
        else
        {
            disconnect(iom, &InputOutputMap::inputDeviceConnected, this, &ControlMap::slotInputDeviceConnected);
            disconnect(iom, &InputOutputMap::profileChanged, this, &ControlMap::slotInputDeviceConnected);
        }
        m_deviceResendConnected = wantResend;
    }

    // Feedback: what runs, from the timer thread (queued here).
    MasterTimer *timer = m_doc->masterTimer();
    const bool wantFeedback = hasLamps();
    if (timer != nullptr && wantFeedback != m_feedbackConnected)
    {
        if (wantFeedback)
        {
            connect(timer, &MasterTimer::functionStarted, this, &ControlMap::slotFunctionStarted,
                    Qt::QueuedConnection);
            connect(timer, &MasterTimer::functionStopped, this, &ControlMap::slotFunctionStopped,
                    Qt::QueuedConnection);
        }
        else
        {
            disconnect(timer, &MasterTimer::functionStarted, this, &ControlMap::slotFunctionStarted);
            disconnect(timer, &MasterTimer::functionStopped, this, &ControlMap::slotFunctionStopped);
        }
        m_feedbackConnected = wantFeedback;
    }

    /* The status sources behind the lights (CS3): a GO carried out, a list
       stopped, a command the guard held, the emergency stop struck or over.
       Each arrives on the thread the command came in on (a plugin's, the
       MasterTimer's), so each is queued: this class is GUI-thread only. */
    ShowControl *sc = m_doc->showControl();
    OutputRuleKeeper *rules = m_doc->outputRuleKeeper();
    if (wantFeedback != m_stateConnected && sc != nullptr && rules != nullptr)
    {
        if (wantFeedback)
        {
            connect(sc, &ShowControl::cueTaken, this, &ControlMap::slotLampsMayHaveChanged,
                    Qt::QueuedConnection);
            connect(sc, &ShowControl::cueListStopped, this, &ControlMap::slotLampsMayHaveChanged,
                    Qt::QueuedConnection);
            connect(sc, &ShowControl::commandHeld, this, &ControlMap::slotGuardHeld,
                    Qt::QueuedConnection);
            connect(rules, &OutputRuleKeeper::emergencyStopStruck, this,
                    &ControlMap::slotLampsMayHaveChanged, Qt::QueuedConnection);
            connect(rules, &OutputRuleKeeper::emergencyStopEnded, this,
                    &ControlMap::slotLampsMayHaveChanged, Qt::QueuedConnection);
        }
        else
        {
            disconnect(sc, &ShowControl::cueTaken, this, &ControlMap::slotLampsMayHaveChanged);
            disconnect(sc, &ShowControl::cueListStopped, this, &ControlMap::slotLampsMayHaveChanged);
            disconnect(sc, &ShowControl::commandHeld, this, &ControlMap::slotGuardHeld);
            disconnect(rules, &OutputRuleKeeper::emergencyStopStruck, this,
                       &ControlMap::slotLampsMayHaveChanged);
            disconnect(rules, &OutputRuleKeeper::emergencyStopEnded, this,
                       &ControlMap::slotLampsMayHaveChanged);
        }
        m_stateConnected = wantFeedback;
    }

    /* A group's level moved somewhere else (its strip, a VC slider, a
       script): the motor fader with its job follows (sendFaderToMotor()). */
    if (m_faderJobs > 0)
        for (const Binding &b : std::as_const(m_bindings))
            if (b.target.type == GroupLevelTarget)
                if (FixtureGroup *g = m_doc->fixtureGroup(b.target.id))
                    connect(g, &FixtureGroup::masterChanged, this, &ControlMap::slotLampsMayHaveChanged,
                            Qt::UniqueConnection);
}

/*****************************************************************************
 * Learning
 *****************************************************************************/

void ControlMap::listen()
{
    m_listening = true;
    m_learnBind = false;
    m_learnButton = false;
    m_pending = false;
    m_notButtons.clear();
    updateConnections();
}

void ControlMap::listenForButton()
{
    m_listening = true;
    m_learnBind = false;
    m_learnButton = true;
    m_pending = false;
    m_notButtons.clear();
    updateConnections();
}

bool ControlMap::isButtonControl(quint32 universe, quint32 channel) const
{
    if (universe == KeyboardUniverse)
        return false;
    // The pad's RT: PadRun makes a pull one press (its own thresholds).
    if (universe == PadUniverse)
        return true;
    InputOutputMap *iom = m_doc->inputOutputMap();
    InputPatch *ip = iom == nullptr ? nullptr : iom->inputPatch(universe);
    if (ip == nullptr)
        return true;
    if (ip->profile() != nullptr)
    {
        const QLCInputChannel *ich = ip->profile()->channel(channel);
        if (ich != nullptr)
        {
            switch (ich->type())
            {
                case QLCInputChannel::Slider:
                case QLCInputChannel::Knob:
                case QLCInputChannel::Encoder:
                    return false;
                default:
                    return true;
            }
        }
    }
    if (ip->pluginName() == QLatin1String("MIDI"))
    {
        // CCs and notes; a program change. Not aftertouch or pitch bend.
        const quint32 c = channel % kMidiChannelSpan;
        return c < kNoteAftertouch || (c >= kProgramChange && c < kProgramChange + 128);
    }
    return true;
}

bool ControlMap::learnButtonHeard(quint32 universe, quint32 channel, uchar value)
{
    const quint64 k = key(universe, channel);
    if (m_notButtons.contains(k) || !isButtonControl(universe, channel))
    {
        m_notButtons.insert(k);
        m_pending = false;
        emit refused(tr("%1 is a fader, knob or encoder. The emergency stop takes a button.")
                         .arg(controlName(universe, channel)));
        return false;
    }
    const bool fresh = !m_pending || m_pendingKey != k || m_pendingAt.elapsed() > m_confirmMs;
    if (fresh)
    {
        m_pending = true;
        m_pendingKey = k;
        m_pendingValue = value;
        m_pendingReleased = false;
        m_pendingAt.start();
        emit confirming(universe, channel);
        return false;
    }
    if (!m_pendingReleased)
    {
        // No release between two presses: a held button repeating says the
        // same value, a fader moving does not.
        if (value != m_pendingValue)
        {
            m_pending = false;
            m_notButtons.insert(k);
            emit refused(tr("%1 sends a range of values: it is a fader or knob, not a button. "
                            "The emergency stop takes a button.").arg(controlName(universe, channel)));
        }
        return false;
    }
    m_pending = false;
    return true;
}

void ControlMap::learn(const Target &target, Mode mode)
{
    m_listening = true;
    m_learnBind = true;
    m_learnButton = target.type == EmergencyStopTarget;
    m_pending = false;
    m_notButtons.clear();
    m_learning = Binding();
    m_learning.target = target;
    m_learning.mode = mode;
    updateConnections();
}

void ControlMap::stopListening()
{
    if (!m_listening)
        return;
    m_listening = false;
    m_learnBind = false;
    m_learnButton = false;
    m_pending = false;
    m_notButtons.clear();
    m_learnSeen.clear();
    updateConnections();
}

bool ControlMap::movesLikeFader(bool releasedSince, qint64 sinceLastMs, uchar last, uchar value, int windowMs)
{
    return !releasedSince && sinceLastMs < windowMs && value != last;
}

void ControlMap::observeLearn(quint64 k, uchar value)
{
    LearnSeen &s = m_learnSeen[k];
    const qint64 since = s.any ? s.at.elapsed() : 0;
    if (s.any)
    {
        // The stop's own rule: different values, no 0 between, under its window.
        if (value != 0 && movesLikeFader(s.last == 0, since, s.last, value, m_estopDebounceMs))
            s.fader = true;
        if (value == s.last)
            return;         // a held button repeating: not a step of anything
        // Latching: one "on" value and 0, alternating, a press apart.
        const bool onOff = value == 0 || s.on == 0 || value == s.on;
        if (!onOff)
            s.latchSteps = 0;
        else if (value == 0 && since < m_latchHoldMs)
        {
            /* A release inside a press's hold: momentary. A latching
               button's 0 is the next press, which comes later than a
               deliberate press is held (a Learn press held half a second
               is still a momentary button). */
            s.quickRelease = true;
            s.latchSteps = 0;
        }
        else if (since < m_latchGapMs)
            s.latchSteps = 0;
        else if (s.latchSteps > 0)
            ++s.latchSteps;
    }
    if (value != 0)
    {
        if (s.on == 0)
            s.on = value;
        if (s.latchSteps == 0 && value == s.on)
            s.latchSteps = 1;
    }
    s.any = true;
    s.last = value;
    s.at.start();
}

bool ControlMap::isKnownContinuous(quint32 universe, quint32 channel) const
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    InputPatch *ip = iom != nullptr && !isComputerControl(universe) ? iom->inputPatch(universe) : nullptr;
    if (ip == nullptr)
        return false;
    if (ip->profile() != nullptr)
        if (const QLCInputChannel *ich = ip->profile()->channel(channel))
            return ich->type() == QLCInputChannel::Slider || ich->type() == QLCInputChannel::Knob
                   || ich->type() == QLCInputChannel::Encoder;
    const SurfaceLayout layout = SurfaceLayout::forProfile(ip->profileName());
    const int i = layout.isValid() ? layout.indexOf(channel) : -1;
    return i >= 0 && (layout.controls().at(i).isFader() || layout.controls().at(i).turns());
}

bool ControlMap::learnSawFader(quint32 universe, quint32 channel) const
{
    if (isComputerControl(universe))
        return false;
    if (!isButtonControl(universe, channel))
        return true;
    const auto it = m_learnSeen.constFind(key(universe, channel));
    return it != m_learnSeen.constEnd() && it->fader;
}

bool ControlMap::learnSawLatching(quint32 universe, quint32 channel) const
{
    const auto it = m_learnSeen.constFind(key(universe, channel));
    return it != m_learnSeen.constEnd() && !it->fader && !it->quickRelease && it->latchSteps >= 3;
}

/*****************************************************************************
 * Names
 *****************************************************************************/

quint32 ControlMap::keyChannel(int key, Qt::KeyboardModifiers modifiers)
{
    switch (key)
    {
        case 0:
        case Qt::Key_unknown:
        case Qt::Key_Shift:
        case Qt::Key_Control:
        case Qt::Key_Meta:
        case Qt::Key_Alt:
        case Qt::Key_AltGr:
        case Qt::Key_CapsLock:
        case Qt::Key_NumLock:
        case Qt::Key_Super_L:
        case Qt::Key_Super_R:
        case Qt::Key_Hyper_L:
        case Qt::Key_Hyper_R:
            return 0;
        default:
            break;
    }
    const Qt::KeyboardModifiers mods = modifiers & (Qt::ShiftModifier | Qt::ControlModifier
                                                    | Qt::AltModifier | Qt::MetaModifier);
    return quint32(QKeyCombination(mods, Qt::Key(key)).toCombined());
}

QString ControlMap::keyName(quint32 channel)
{
    return QKeySequence(QKeyCombination::fromCombined(int(channel))).toString(QKeySequence::NativeText);
}

QString ControlMap::padRtName()
{
    return tr("Pad RT (R2)");
}

QString ControlMap::padRtDefaultText()
{
    return tr("the armed hit at the show's place (default)");
}

QList<quint32> ControlMap::padRtHits(bool *letGoOnly) const
{
    QList<quint32> out;
    if (letGoOnly != nullptr)
        *letGoOnly = false;
    ShowTreeController *st = m_doc->showTree();
    if (st == nullptr)
        return out;
    /* As armedOn(), by the hits' own rule only: the place runs (never a
       selection in Design -- RT fires in Operate) and the hit is armed. */
    QList<Binding> live;
    int best = -1;
    for (int i : m_byControl.value(key(PadUniverse, PadRtChannel)))
    {
        const Binding &b = m_bindings.at(i);
        if (b.target.type != HitTarget || !placeRuns(b.place) || !st->isHitArmed(b.target.id)
            || m_heldSongs.contains(targetKey(b.target)))
            continue;
        const int rank = placeRank(b.place.scope);
        if (rank > best)
        {
            live.clear();
            best = rank;
        }
        if (rank == best)
            live << b;
    }
    if (live.isEmpty())
    {
        /* None live here, but one assigned to RT still plays (its place has
           ended): the pull lets it go, as a trigger may always let go of
           what it runs -- never the default firing something else. */
        for (int i : m_byControl.value(key(PadUniverse, PadRtChannel)))
        {
            const Binding &b = m_bindings.at(i);
            const Function *f = b.target.type == HitTarget ? m_doc->function(st->lookFunction(b.target.id)) : nullptr;
            if (f != nullptr && f->isRunning() && !out.contains(b.target.id))
                out << b.target.id;
        }
        if (letGoOnly != nullptr)
            *letGoOnly = !out.isEmpty();
        return out;
    }
    // Two places of one scope live at once (two running lists): the run list's, else the first.
    Place chosen = live.first().place;
    for (const Binding &b : std::as_const(live))
        if (isRunListPlace(b.place))
        {
            chosen = b.place;
            break;
        }
    for (const Binding &b : std::as_const(live))
        if (b.place == chosen && !out.contains(b.target.id))
            out << b.target.id;
    return out;
}

QString ControlMap::padRtNow() const
{
    const QList<quint32> hits = padRtHits();
    if (hits.isEmpty())
        return tr("the armed hit");
    ShowTreeController *st = m_doc->showTree();
    QStringList names;
    for (quint32 h : hits)
    {
        const ShowTree::Cue *c = st != nullptr ? st->cue(h) : nullptr;
        QString name = c != nullptr ? c->name : QString();
        if (name.isEmpty())
            if (const Function *f = st != nullptr ? m_doc->function(st->lookFunction(h)) : nullptr)
                name = f->name();
        names << name;
    }
    return tr("Hit \u25b8 %1").arg(names.join(QStringLiteral(" / ")));
}

void ControlMap::notePadControls()
{
    /* Asked once per bound control here (a binding changed, a device came
       or went), never per press: padRole() asks the plugin. Sticky for the
       show: a control once seen as a pad's stays refused when the pad goes
       (a value delivered after it dropped must not fire one press). */
    if (!PadRun::padRunSupported())
        return;
    const ProgrammerController *pc = m_doc->programmer();
    if (pc == nullptr)
        return;
    for (const Binding &b : std::as_const(m_bindings))
    {
        if (isComputerControl(b.universe))
            continue;
        const quint64 k = key(b.universe, b.channel);
        if (!m_padControls.contains(k) && pc->padRole(b.universe, b.channel) != GamepadRole::None)
            m_padControls.insert(k);
    }
}

void ControlMap::repatchPadControls(quint32 universe)
{
    /* Another input on @p universe (or its profile set). A board that is
       not a pad there: its controls are no pad's any more. No input (a pad
       unplugged or unpatched): kept, as a pad that goes. Then the pad's
       controls are noted, so a trigger made before the pad was patched is
       refused from its first press. */
    if (!PadRun::padRunSupported() || isComputerControl(universe))
        return;
    const ProgrammerController *pc = m_doc->programmer();
    const InputOutputMap *iom = m_doc->inputOutputMap();
    if (pc == nullptr || iom == nullptr)
        return;
    const QSet<quint64> was = m_padControls;
    const InputPatch *ip = universe < iom->universesCount() ? iom->inputPatch(universe) : nullptr;
    if (ip != nullptr && ip->plugin() != nullptr && !pc->isPadUniverse(universe))
    {
        for (auto it = m_padControls.begin(); it != m_padControls.end();)
            it = quint32(*it >> 32) == universe ? m_padControls.erase(it) : std::next(it);
    }
    notePadControls();
    if (m_padControls != was)
        emit bindingsChanged();     // the table's "Dark (kept: …)" and the lamps
}

QString ControlMap::padControlReason(const Binding &b) const
{
    if (isComputerControl(b.universe) || b.target.type == EmergencyStopTarget || !PadRun::padRunSupported()
        || !m_padControls.contains(key(b.universe, b.channel)))
        return QString();
    return tr("%1 is a game pad's control, its Run map's: a show trigger there would fire on one press, "
              "without the arm and the safety. Kept, never fired here; only a hit may go on the pad's RT.")
        .arg(controlName(b.universe, b.channel));
}

bool ControlMap::isPadRt(quint32 universe, quint32 channel) const
{
    if (isComputerControl(universe) || !PadRun::padRunSupported())
        return false;
    const ProgrammerController *pc = m_doc->programmer();
    return pc != nullptr && pc->padRole(universe, channel) == GamepadRole::RightTrigger;
}

QString ControlMap::controlName(quint32 universe, quint32 channel) const
{
    if (universe == KeyboardUniverse)
        return tr("Key · %1").arg(keyName(channel));
    if (universe == PadUniverse)
        return padRtName();
    InputOutputMap *iom = m_doc->inputOutputMap();
    QString uni = iom == nullptr ? QString() : iom->getUniverseNameByIndex(universe);
    if (uni.isEmpty())
        uni = tr("Universe %1").arg(universe + 1);

    InputPatch *ip = iom == nullptr ? nullptr : iom->inputPatch(universe);
    QString what;
    if (ip != nullptr && ip->profile() != nullptr)
    {
        QLCInputChannel *ich = ip->profile()->channel(channel);
        if (ich != nullptr && !ich->name().isEmpty())
            what = ich->name();
    }
    if (what.isEmpty() && ip != nullptr && ip->plugin() != nullptr)
    {
        what = ip->plugin()->inputChannelName(ip->input(), channel);
        if (what.isEmpty() && ip->pluginName() == QLatin1String("MIDI"))
        {
            const quint32 midiCh = channel / kMidiChannelSpan + 1;
            const quint32 c = channel % kMidiChannelSpan;
            if (c < kNoteOffset)
                what = tr("CC %1, MIDI ch %2").arg(c).arg(midiCh);
            else if (c < kNoteAftertouch)
                what = tr("Note %1 (%2), MIDI ch %3").arg(c - kNoteOffset).arg(noteName(c - kNoteOffset)).arg(midiCh);
            else if (c >= kProgramChange && c < kProgramChange + 128)
                what = tr("Program %1, MIDI ch %2").arg(c - kProgramChange).arg(midiCh);
        }
        else if (what.isEmpty() && ip->pluginName() == QLatin1String("OSC"))
        {
            what = tr("OSC message %1").arg(channel + 1);
        }
    }
    if (what.isEmpty())
        what = tr("Channel %1").arg(channel + 1);
    return tr("%1 · %2").arg(uni, what);
}

bool ControlMap::targetExists(const Target &target) const
{
    switch (target.type)
    {
        case FunctionTarget:
            return m_doc->function(target.id) != nullptr;
        case CueListTarget:
        case CueListBackTarget:
            return m_doc->showTree()->cueList(target.id) != nullptr;
        case CueTarget:
        case HitTarget:
            return m_doc->showTree()->cue(target.id) != nullptr;
        case EmergencyStopTarget:
            return true;
        case FlashGroupTarget:
        case GroupLevelTarget:
            return m_doc->fixtureGroup(target.id) != nullptr;
        case TapTarget:
        case EffectSpeedTarget:
            return m_doc->speedMasters() != nullptr && int(target.id) < m_doc->speedMasters()->count();
        case SubGoTarget:
        case FadeStopTarget:
        case BlackoutTarget:
        case BlindTarget:
        case NextSongTarget:
        case PreviousSongTarget:
        case EditLiveStoreTarget:
        case ClearSelectionTarget:
        case EffectSizeTarget:
        case CycleTimelineTarget:
        case RecordCueTarget:
        case UpdateCueTarget:
        case DesignOperateTarget:
        case FireHitTarget:
            return true;
        case SpotterStatusTarget:
            return spotterIndex(target.id) >= 0;
    }
    return false;
}

QString ControlMap::targetName(const Target &target) const
{
    ShowTreeController *st = m_doc->showTree();
    switch (target.type)
    {
        case FunctionTarget:
        {
            Function *f = m_doc->function(target.id);
            if (f == nullptr)
                break;
            return tr("%1: %2").arg(Function::typeToString(f->type()), f->name());
        }
        case CueListTarget:
        {
            const ShowTree::CueList *l = st->cueList(target.id);
            if (l == nullptr)
                break;
            return tr("Cue list: %1").arg(l->name);
        }
        case CueListBackTarget:
        {
            const ShowTree::CueList *l = st->cueList(target.id);
            if (l == nullptr)
                break;
            return tr("Back: %1").arg(l->name);
        }
        case CueTarget:
        {
            const ShowTree::Cue *c = st->cue(target.id);
            const ShowTree::CueList *l = st->listOfCue(target.id);
            if (c == nullptr || l == nullptr)
                break;
            const QString number = st->cueNumber(*l, l->indexOf(target.id));
            return c->name.isEmpty() ? tr("Cue %1 of %2").arg(number, l->name)
                                     : tr("Cue %1 %2 of %3").arg(number, c->name, l->name);
        }
        case HitTarget:
        {
            const ShowTree::Cue *c = st->cue(target.id);
            if (c == nullptr)
                break;
            // A cue's hit by its number: "Hit: 1.1.2.H1 Ahhh".
            const QString code = st->hitCode(target.id);
            // One nobody named, outside a cue: as the tree has it, never a bare "Hit:".
            if (code.isEmpty() && c->name.trimmed().isEmpty())
                return tr("%1 (no name)").arg(st->hitName(target.id));
            return tr("Hit: %1").arg(code.isEmpty() ? c->name : QStringLiteral("%1 %2").arg(code, c->name).trimmed());
        }
        case EmergencyStopTarget:
            return tr("Emergency stop (ALL OFF)");
        case SubGoTarget:
            return tr("Sub GO");
        case FadeStopTarget:
            return tr("Fade and stop (%1 s)").arg(target.id);
        case BlackoutTarget:
            return tr("Blackout");
        case BlindTarget:
            return tr("Blind");
        case FlashGroupTarget:
        case GroupLevelTarget:
        {
            const FixtureGroup *g = m_doc->fixtureGroup(target.id);
            if (g == nullptr)
                break;
            return target.type == FlashGroupTarget ? tr("Flash: %1").arg(g->name())
                                                   : tr("Level: %1").arg(g->name());
        }
        case NextSongTarget:
            return tr("Next song");
        case PreviousSongTarget:
            return tr("Previous song");
        case EditLiveStoreTarget:
            return tr("Edit Live: Store");
        case ClearSelectionTarget:
            return tr("Clear the selection");
        case TapTarget:
        case EffectSpeedTarget:
        {
            const SpeedMasters *sm = m_doc->speedMasters();
            if (sm == nullptr || int(target.id) >= sm->count())
                break;
            return target.type == TapTarget ? tr("Tap: %1").arg(sm->name(int(target.id)))
                                            : tr("Effect speed: %1").arg(sm->name(int(target.id)));
        }
        case EffectSizeTarget:
            return tr("Effect size");
        case CycleTimelineTarget:
            return tr("Cycle (Timeline)");
        case RecordCueTarget:
            return tr("Record into Cue");
        case UpdateCueTarget:
            return tr("Update Cue");
        case DesignOperateTarget:
            return tr("Design / Operate");
        case FireHitTarget:
            return tr("Fire Hit");
        case SpotterStatusTarget:
        {
            const int i = spotterIndex(target.id);
            if (i < 0)
                return tr("Spotter status: gone (removed from the show)");
            return tr("Spotter status: %1").arg(m_doc->outputRuleKeeper()->spotterPeople().at(i).name);
        }
    }
    return tr("(gone)");
}

QString ControlMap::modeName(Mode mode, TargetType type)
{
    const bool list = isListType(type);
    if (type == EmergencyStopTarget)
        return tr("ALL OFF (each press; never held)");
    if (isFaderJob(type))
        return tr("Follows the fader");
    if (type == FlashGroupTarget)
        return tr("While held");
    if (type == BlackoutTarget || type == BlindTarget || type == CycleTimelineTarget)
        return tr("On, then off");
    if (type == SpotterStatusTarget)
        return tr("Lamp only (a press does nothing)");
    if (isJobType(type))
        return tr("Each press");
    if (type == CueListBackTarget)
        return mode == StopOnly ? tr("Stop the list") : tr("Back");
    switch (mode)
    {
        case Toggle:    return list ? tr("GO") : tr("Toggle");
        case Momentary: return list ? tr("GO while held") : tr("Momentary (on while held)");
        case StartOnly: return list ? tr("GO") : tr("Start only");
        case StopOnly:  return list ? tr("Stop the list") : tr("Stop only");
    }
    return QString();
}

QList<ControlMap::Mode> ControlMap::modesFor(TargetType type)
{
    switch (type)
    {
        case EmergencyStopTarget:
            return { StartOnly };
        case CueListBackTarget:
            // Back acts on the press; held, the release does nothing.
            return { Toggle, StopOnly };
        case CueListTarget:
        case CueTarget:
            return { Toggle, Momentary, StopOnly };
        case FunctionTarget:
        case HitTarget:
            break;
        case BlackoutTarget:
        case BlindTarget:
        case CycleTimelineTarget:
            return { Toggle };
        case FlashGroupTarget:
        case FireHitTarget:
            return { Momentary };
        case SubGoTarget:
        case FadeStopTarget:
        case NextSongTarget:
        case PreviousSongTarget:
        case EditLiveStoreTarget:
        case ClearSelectionTarget:
        case TapTarget:
        case GroupLevelTarget:
        case EffectSpeedTarget:
        case EffectSizeTarget:
        case SpotterStatusTarget:
        case RecordCueTarget:
        case UpdateCueTarget:
        case DesignOperateTarget:
            return { StartOnly };
    }
    return { Toggle, Momentary, StartOnly, StopOnly };
}

QString ControlMap::typeToString(TargetType type)
{
    switch (type)
    {
        case FunctionTarget: return QStringLiteral("Function");
        case CueListTarget:  return QStringLiteral("CueList");
        case CueTarget:      return QStringLiteral("Cue");
        case HitTarget:      return QStringLiteral("Hit");
        case EmergencyStopTarget: return QStringLiteral("EmergencyStop");
        case CueListBackTarget: return QStringLiteral("CueListBack");
        case SubGoTarget: return QStringLiteral("SubGo");
        case FadeStopTarget: return QStringLiteral("FadeStop");
        case BlackoutTarget: return QStringLiteral("Blackout");
        case BlindTarget: return QStringLiteral("Blind");
        case FlashGroupTarget: return QStringLiteral("FlashGroup");
        case NextSongTarget: return QStringLiteral("NextSong");
        case PreviousSongTarget: return QStringLiteral("PreviousSong");
        case EditLiveStoreTarget: return QStringLiteral("EditLiveStore");
        case ClearSelectionTarget: return QStringLiteral("ClearSelection");
        case TapTarget: return QStringLiteral("Tap");
        case GroupLevelTarget: return QStringLiteral("GroupLevel");
        case EffectSpeedTarget: return QStringLiteral("EffectSpeed");
        case EffectSizeTarget: return QStringLiteral("EffectSize");
        case CycleTimelineTarget: return QStringLiteral("CycleTimeline");
        case SpotterStatusTarget: return QStringLiteral("SpotterStatus");
        case RecordCueTarget: return QStringLiteral("RecordCue");
        case UpdateCueTarget: return QStringLiteral("UpdateCue");
        case DesignOperateTarget: return QStringLiteral("DesignOperate");
        case FireHitTarget: return QStringLiteral("FireHit");
    }
    return QString();
}

bool ControlMap::stringToType(const QString &str, TargetType *type)
{
    static const TargetType all[] = { FunctionTarget, CueListTarget, CueTarget, HitTarget,
                                      EmergencyStopTarget, CueListBackTarget,
                                      SubGoTarget, FadeStopTarget, BlackoutTarget, BlindTarget,
                                      FlashGroupTarget, NextSongTarget, PreviousSongTarget,
                                      EditLiveStoreTarget, ClearSelectionTarget, TapTarget,
                                      GroupLevelTarget, EffectSpeedTarget, EffectSizeTarget,
                                      CycleTimelineTarget, SpotterStatusTarget, RecordCueTarget,
                                      UpdateCueTarget, DesignOperateTarget, FireHitTarget };
    for (TargetType t : all)
    {
        if (typeToString(t) == str)
        {
            *type = t;
            return true;
        }
    }
    return false;
}

QString ControlMap::modeToString(Mode mode)
{
    switch (mode)
    {
        case Toggle:    return QStringLiteral("Toggle");
        case Momentary: return QStringLiteral("Momentary");
        case StartOnly: return QStringLiteral("StartOnly");
        case StopOnly:  return QStringLiteral("StopOnly");
    }
    return QString();
}

bool ControlMap::stringToMode(const QString &str, Mode *mode)
{
    static const Mode all[] = { Toggle, Momentary, StartOnly, StopOnly };
    for (Mode m : all)
    {
        if (modeToString(m) == str)
        {
            *mode = m;
            return true;
        }
    }
    return false;
}

/*****************************************************************************
 * Input
 *****************************************************************************/

void ControlMap::handleInput(quint32 universe, quint32 channel, uchar value)
{
    const quint64 k = key(universe, channel);
    // A stop chord's key pressed: the other key's waiting trigger is the stop's now (m_chordWait).
    DeskRecord *chordDesk = universe != KeyboardUniverse ? m_doc->deskRecord() : nullptr;
    const bool chordKey = !m_chordReplay && chordDesk != nullptr && chordDesk->isChordKey(universe, channel);
    if (chordKey && value > 0)
    {
        const quint64 partner = key(universe, chordDesk->chordPartnerOf(universe, channel));
        if (m_chordWait.contains(partner))
            m_chordSpoiled.insert(partner);
    }
    // A guarded job's second control (Q355): the board's Shift, held or not.
    if (m_guardedJobs > 0 && universe != KeyboardUniverse)
        noteShift(universe, channel, value);
    /* A hand on a motor fader with a job (its touch sensor): the motor leaves
       it alone. A touch-off always gets here, whoever owns the sensor now (a
       mode switched under a held hand must not leave the motor stuck). */
    if ((m_faderJobs > 0 || !m_faderTouched.isEmpty()) && universe != KeyboardUniverse)
        noteFaderTouch(universe, channel, value);
    // A touched fader that moves (whoever owns it now): its touch is live (expireTouches()).
    if (!m_faderTouched.isEmpty() && m_faderTouched.contains(k) && m_touchClock.isValid())
        m_touchSeen.insert(k, m_touchClock.elapsed());
    /* A mixer board's strips and transport in its mode (the P1-M's Timeline):
       BoardTransport's, not a trigger's. A held press still lets go. */
    if (universe != KeyboardUniverse && m_transport->owns(universe, channel) && !(value == 0 && heldHere(k)))
    {
        if (m_listening && value > 0)
            emit refused(tr("%1 is the %2's own key (its strips, BANK, mode key and transport): choose another "
                            "control.").arg(controlName(universe, channel), m_transport->boardName(universe)));
        return;
    }
    /* This computer's desk has the control (Q309, Q315): its STOP, GM, GO or
       Back. No trigger here is armed on it, the show's stop included (on the
       desk's STOP the desk stops the show itself; on another role it is
       blocked), and a Learn is told whose it is. A press held from before
       the desk took it still lets go. */
    DeskRecord::Role role = DeskRecord::Stop;
    if (universe != KeyboardUniverse && m_doc->deskRecord() != nullptr
        && m_doc->deskRecord()->isDeskControl(universe, channel, &role)
        && !(value == 0 && heldHere(k)))
    {
        if (m_listening && value > 0)
            emit refused(tr("%1 is this computer's %2 (Control ▸ Control Surfaces… ▸ Desk Roles). Choose another control.")
                             .arg(controlName(universe, channel), DeskRecord::roleName(role)));
        return;
    }
    /* This computer's console job has it (Q431, Q309): it fires here, below,
       through the same press path as a show's job; the show's own trigger
       on it is never armed (armedOn()). A Learn is told whose it is. */
    const Binding *deskJob = universe != KeyboardUniverse ? deskJobAt(k) : nullptr;
    if (deskJob != nullptr && m_listening && value > 0)
    {
        emit refused(tr("%1 is this computer's %2 (Control ▸ Control Surfaces…). Choose another control.")
                         .arg(controlName(universe, channel), targetName(deskJob->target)));
        return;
    }
    /* A surface page has it in Design (SurfacePages, Q332 a): the show's
       trigger on it waits for Operate. A Learn still hears it, so a key can
       be given its Operate job from Design. */
    if (!m_listening && universe != KeyboardUniverse && m_doc->inputOutputMap() != nullptr
        && m_doc->inputOutputMap()->isPageControl(universe, channel) && !(value == 0 && heldHere(k)))
        return;
    // Learning: what the control sends says whether it is a fader or a latch.
    if (m_listening && universe != KeyboardUniverse)
        observeLearn(k, value);
    if (value == 0)
    {
        // A release: the stop's next non-zero is a new press, and what was
        // said about a held press can be said again.
        auto h = m_estopHeld.find(k);
        if (h != m_estopHeld.end())
            h->released = true;
        m_blockedHeld.remove(k);
        // A real release arms a trigger after a replug (isTriggerDump()).
        if (!m_backAt.isEmpty())
            isTriggerDump(universe, channel, 0, QString());
    }

    // The emergency stop comes before anything else, learning included: a
    // learn that is left listening (a panel closed, a dialog open) must never
    // eat the press that stops the show. Only the press that taught it, still
    // held, is swallowed below.
    /* A device that came back sends its whole state (phase R): a stop that
       said 0 first is at rest, and a non-zero right after it is the dump,
       not a press -- ignored once, never more (isStateDump()). A first
       non-zero is a press (it fires, once). */
    if (universe != KeyboardUniverse && !m_backAt.isEmpty() && stopOn(k) != nullptr
        && isStateDump(k, value))
        return;

    if (value > 0 && universe != KeyboardUniverse)
    {
        const Binding *stop = stopOn(k);
        const bool isStop = stop != nullptr;
        // The press that taught the stop is swallowed until its release; a
        // release that was lost must not swallow the first real press for long.
        if (isStop && m_swallow.contains(k))
        {
            // The first value after it may be the held press repeating; a
            // second one, or a second of quiet, is a real press.
            if (m_swallowSeen.contains(k) || (m_swallowAt.contains(k) && m_swallowAt.value(k).elapsed() > 1000))
                endSwallow(k);
            else
                m_swallowSeen.insert(k);
        }
        if (isStop && !m_swallow.contains(k))
        {
            emergencyStop(*stop, value);
            return;
        }
    }

    /* This computer's desk is learning a role: its presses fire nothing of
       the show's (as this map's own Learn fires nothing). The emergency
       stop above still stops; releases still let go. */
    if (value > 0 && universe != KeyboardUniverse && m_doc->deskRecord() != nullptr
        && m_doc->deskRecord()->isLearning())
        return;
    // A controller's setup is listening to this board (Identify): the same.
    if (value > 0 && universe != KeyboardUniverse && m_doc->inputOutputMap()->isSetupHeld(universe))
        return;

    // A computer key is learned by the dialog itself, never from here.
    if (m_listening && m_learnButton && m_pending && value == 0 && k == m_pendingKey)
        m_pendingReleased = true;
    if (m_listening && value > 0 && universe != KeyboardUniverse)
    {
        if (stopOn(k) != nullptr)
        {
            // Its held learn press (swallowed above): not a new choice.
            emit refused(tr("%1 is the emergency stop. Choose another control.")
                             .arg(controlName(universe, channel)));
            return;
        }
        // The emergency stop learns a button, and a second press says so.
        if (m_learnButton && !learnButtonHeard(universe, channel, value))
            return;
        const bool bind = m_learnBind;
        m_listening = false;
        m_learnBind = false;
        m_learnButton = false;
        // The press that taught it is held: it doesn't fire what it was
        // bound to, and its release isn't a release of the binding.
        // A control still held from before (its press never let go) is let
        // go first, so the new binding's first press is a press.
        if (m_down.remove(k))
        {
            const Binding held = m_pressed.take(k);
            if (m_fired.remove(k) && held.target.isValid())
                release(held);
        }
        m_swallow.insert(k);
        m_swallowAt[k].start();
        m_swallowSeen.remove(k);
        // A hit learned on a pad's RT is the pad's RT (Q439), whichever pad pulls it.
        const bool padRt = bind && padMayFire(m_learning.target) && isPadRt(universe, channel);
        if (bind)
        {
            Binding nb = m_learning;
            nb.universe = padRt ? PadUniverse : universe;
            nb.channel = padRt ? PadRtChannel : channel;
            setBinding(nb);
        }
        else
        {
            updateConnections();
        }
        emit heard(padRt ? PadUniverse : universe, padRt ? PadRtChannel : channel);
        return;
    }

    if (!m_swallow.isEmpty() && m_swallow.contains(k))
    {
        if (value == 0)
            endSwallow(k);
        return;
    }
    // A fader's job follows every value it sends, 0 too: never a press.
    if (m_faderJobs > 0)
        if (const Binding *fj = faderJobOn(k))
        {
            faderJob(*fj, value);
            return;
        }
    if (value == 0 && chordKey)
    {
        // A stop chord's key let go: the press the stop took is over; a waiting one fires now, unless spoiled.
        if (m_chordEaten.remove(k))
            return;
        auto w = m_chordWait.find(k);
        if (w != m_chordWait.end())
        {
            const uchar pressed = w.value();
            m_chordWait.erase(w);
            if (!m_chordSpoiled.remove(k))
            {
                m_chordReplay = true;
                handleInput(universe, channel, pressed);
                handleInput(universe, channel, 0);
                m_chordReplay = false;
            }
            return;
        }
    }
    if (value == 0)
    {
        // A release lets go of what its press fired, as it was bound then.
        if (!m_down.remove(k))
            return;
        const Binding pressed = m_pressed.take(k);
        if (m_fired.remove(k) && pressed.target.isValid())
            release(pressed);
        if (m_bindings.isEmpty())
            updateConnections();        // nothing held, nothing bound: stop listening
        return;
    }
    if (!m_byControl.contains(k) && deskJobAt(k) == nullptr)
        return;
    // A press is the edge from 0: a fader or an aftertouch going on
    // sending values is still the one press.
    if (m_down.contains(k))
        return;
    /* A key of its board's stop chord: the chord's other key already down
       makes this press the stop's (BoardTransport does the same for the
       P1-M); else its trigger waits for the release (m_chordWait). A
       "pressed" in a replugged device's dump is the dump's. */
    if (chordKey)
    {
        /* These boards send no repeat while a key is held: a press of a key
           still waiting (or taken) is a new press, its release lost. */
        m_chordWait.remove(k);
        m_chordSpoiled.remove(k);
        m_chordEaten.remove(k);
        // The other key down, however long ago: the pair is the stop's (or too slow to be one), never this trigger's.
        if (chordDesk->chordPartnerDown(universe, channel)
            || (!m_backAt.isEmpty() && isTriggerDump(universe, channel, value, dumpName(k))))
        {
            m_chordEaten.insert(k);
            return;
        }
        m_chordWait.insert(k, value);
        return;
    }
    /* After a replug the device dumps its state: a "pressed" with no
       release first is not the operator's, and an unwanted GO is worse
       than a missed one (phase R). The stop has its own rule above. The
       control counts as held: one really held across the replug and
       resending fires only after a release then a press. */
    if (!m_backAt.isEmpty() && stopOn(k) == nullptr
        && isTriggerDump(universe, channel, value, dumpName(k)))
    {
        m_down.insert(k);
        return;
    }
    m_down.insert(k);
    /* The narrowest armed place has the control (Q296); several there step
       through, one per press (Q303). None armed: one whose function runs
       may still let go of it (letting go is always allowed); else the
       press does nothing, and says where its triggers work. */
    Binding b;
    bool live = true;
    if (!pick(k, &b, true))
    {
        const Binding *running = runningOn(k);
        if (running == nullptr)
        {
            sayNotLive(k);
            return;
        }
        b = *running;
        live = false;
    }
    m_pressed.insert(k, b);
    if (press(b, live))
        m_fired.insert(k);
}

QString ControlMap::stopProblem() const
{
    const Binding *b = binding(emergencyStop());
    if (b == nullptr)
        return QString();
    if (isKey(*b))
        return tr("a computer key cannot be the stop");
    if (!isButtonControl(b->universe, b->channel))
        return tr("is a fader or knob");
    if (m_estopFlagged.contains(key(b->universe, b->channel)))
        return tr("moves like a fader");
    return QString();
}

void ControlMap::say(quint64 k, const QString &why)
{
    auto it = m_blockedHeld.find(k);
    if (it != m_blockedHeld.end() && it->elapsed() < 1000)
        return;
    m_blockedHeld[k].start();
    // A board's key: its Board Log has what the footer was told (bench R1.3: F1 left no trace of it).
    const quint32 universe = quint32(k >> 32);
    if (universe != KeyboardUniverse && universe != PadUniverse && m_doc->surfaceSetup() != nullptr)
        m_doc->surfaceSetup()->boardLog()->note(universe, tr("Footer: %1").arg(why));
    emit blocked(why);
}

void ControlMap::dropChordKeys(quint32 universe)
{
    auto mine = [universe](quint64 k) { return universe == UINT_MAX || quint32(k >> 32) == universe; };
    for (auto it = m_chordWait.begin(); it != m_chordWait.end();)
        it = mine(it.key()) ? m_chordWait.erase(it) : std::next(it);
    for (auto it = m_chordSpoiled.begin(); it != m_chordSpoiled.end();)
        it = mine(*it) ? m_chordSpoiled.erase(it) : std::next(it);
    for (auto it = m_chordEaten.begin(); it != m_chordEaten.end();)
        it = mine(*it) ? m_chordEaten.erase(it) : std::next(it);
}

void ControlMap::sayNotLive(quint64 k)
{
    const quint32 universe = quint32(k >> 32), channel = quint32(k & 0xFFFFFFFF);
    // A hit at a live place that may not fire: its own reason first.
    if (const Binding *hit = refusedHitOn(k))
    {
        say(k, tr("Not fired: %1. %2").arg(targetName(hit->target), refusalFor(hit->target)));
        return;
    }
    /* Kept from its control (the board's Shift or chord key, a GO's, its
       song held): that is why -- said of the trigger the press was for, the
       narrowest whose place is live (else the narrowest). */
    const Binding *meant = nullptr;
    QString meantWhy;
    int meantScore = -1;
    for (const Binding &b : m_bindings)
    {
        if (b.universe != universe || b.channel != channel)
            continue;
        QString why = padControlReason(b);
        if (why.isEmpty())
            why = boardKeyReason(b);
        if (why.isEmpty())
            why = shadowReason(b);
        if (why.isEmpty())
            why = heldReason(b.target);
        if (why.isEmpty())
            continue;
        const int score = (isPlaceLive(b.place) ? 100 : 0) + placeRank(b.place.scope);
        if (score > meantScore)
        {
            meant = &b;
            meantWhy = why;
            meantScore = score;
        }
    }
    if (meant != nullptr)
    {
        say(k, tr("Not fired: %1: %2").arg(targetName(meant->target), meantWhy));
        return;
    }
    say(k, tr("Not fired: %1 is not live here. %2")
               .arg(controlName(universe, channel), placesText(bindingsOn(universe, channel))));
}

/* The iCON P1-M's SHIFT and TRACK were panels of its touchscreen (notes 70 and
   40); it has no such keys, and its Shift is LATCH (78), its mode key FLIP (50)
   (053, bench 2.1). A show saved with a binding on the old notes keeps it on
   the new keys. */
quint32 ControlMap::p1mKeyNow(quint32 universe, quint32 channel) const
{
    if (channel != 198 && channel != 168)
        return channel;
    InputOutputMap *iom = m_doc->inputOutputMap();
    InputPatch *ip = iom != nullptr ? iom->inputPatch(universe) : nullptr;
    if (ip == nullptr || ip->profileName() != QStringLiteral("iCON P1-M"))
        return channel;
    const quint32 to = channel == 198 ? 206 : 178;
    return bindingsOn(universe, to).isEmpty() ? to : channel;
}

bool ControlMap::migrateP1mKeys(quint32 universe)
{
    bool any = false;
    for (Binding &b : m_bindings)
        if (b.universe == universe)
        {
            const quint32 to = p1mKeyNow(universe, b.channel);
            if (to != b.channel)
            {
                b.channel = to;
                any = true;
            }
        }
    return any;
}

void ControlMap::slotInputDeviceChanged(quint32 universe)
{
    // The controller went away or came back: whatever it held is let go (its
    // release never comes), and a first press waiting for its second is dropped.
    m_pending = false;
    // A pad that came (back): its controls are its Run map's from now on.
    notePadControls();
    // Its Shift too (Q355 review): a guarded job's second control is a hand
    // on it now, never one held as the cable went.
    if (m_shiftDown.remove(universe))
        slotLampsMayHaveChanged();
    // Its faders: where they are is not known any more (picked up again).
    for (auto it = m_pickups.begin(); it != m_pickups.end(); ++it)
        if (quint32(it.key() >> 32) == universe)
            it->reset();
    for (const quint64 k : m_swallow.values())
        if (quint32(k >> 32) == universe)
            endSwallow(k);
    for (const quint64 k : m_estopHeld.keys())
        if (quint32(k >> 32) == universe)
            m_estopHeld.remove(k);
    for (const quint64 k : m_swallowAt.keys())
        if (quint32(k >> 32) == universe)
            m_swallowAt.remove(k);
    QList<quint32> held;
    for (quint64 k : std::as_const(m_down))
        if (quint32(k >> 32) == universe)
            held << quint32(k & 0xFFFFFFFF);
    m_releasingLost = true;
    for (quint32 ch : held)
        handleInput(universe, ch, 0);
    m_releasingLost = false;
}

void ControlMap::slotInputDeviceBack(quint32 universe)
{
    m_backAt[universe].start();
    m_shiftDown.remove(universe);       // as slotInputDeviceChanged()
    for (auto it = m_pickups.begin(); it != m_pickups.end(); ++it)
        if (quint32(it.key() >> 32) == universe)
            it->reset();
    for (const quint64 k : m_backHeard.values())
        if (quint32(k >> 32) == universe)
            m_backHeard.remove(k);
    for (const quint64 k : m_backAtRest.values())
        if (quint32(k >> 32) == universe)
            m_backAtRest.remove(k);
    for (const quint64 k : m_backReleased.values())
        if (quint32(k >> 32) == universe)
            m_backReleased.remove(k);
    for (const quint64 k : m_backSaid.values())
        if (quint32(k >> 32) == universe)
            m_backSaid.remove(k);
}

bool ControlMap::isTriggerDump(quint32 universe, quint32 channel, uchar value, const QString &what)
{
    if (universe == KeyboardUniverse || m_releasingLost)
        return false;
    auto at = m_backAt.find(universe);
    if (at == m_backAt.end())
        return false;
    if (at->elapsed() >= m_dumpWindowMs)
    {
        // The window is over: everything from here is the operator's.
        m_backAt.erase(at);
        return false;
    }
    const quint64 k = key(universe, channel);
    /* The first kDumpBurstMs is the device's burst, never a hand: OpenDeck
       dumps a key as 0, 127, 0, and its leading 0 is no release. Anything
       non-zero in it is the dump; a 0 in it arms nothing. */
    const bool burst = at->elapsed() < m_dumpBurstMs;
    if (value == 0)
    {
        if (!burst)
            m_backReleased.insert(k);   // a release: its next press is one
        return false;
    }
    if (!burst && m_backReleased.contains(k))
        return false;
    // "Pressed" with no release first: the device's dump. Ignored, said once.
    if (!m_backSaid.contains(k))
    {
        m_backSaid.insert(k);
        qDebug() << "[ControlMap]" << what << "value" << value << "ignored: the device's state dump after it came back";
        emit stateDumpIgnored(universe, channel, what);
    }
    return true;
}

QString ControlMap::dumpName(quint64 k) const
{
    if (const Binding *dj = deskJobAt(k))
        return tr("this computer's %1").arg(targetName(dj->target));
    const auto on = m_byControl.value(k);
    if (on.isEmpty())
        return QString();
    const Target &t = m_bindings.at(on.first()).target;
    ShowTreeController *st = m_doc->showTree();
    const ShowTree::CueList *l = st != nullptr ? st->cueList(t.id) : nullptr;
    if (t.type == CueListTarget && l != nullptr)
        return tr("GO of %1").arg(l->name);
    if (t.type == CueListBackTarget && l != nullptr)
        return tr("Back of %1").arg(l->name);
    return targetName(t);
}

bool ControlMap::isStateDump(quint64 k, uchar value)
{
    const quint32 universe = quint32(k >> 32);
    auto at = m_backAt.find(universe);
    if (at == m_backAt.end())
        return false;
    if (at->elapsed() >= m_dumpWindowMs)
    {
        // The window is over: everything from here is the operator's.
        m_backAt.erase(at);
        return false;
    }
    if (!m_backHeard.contains(k))
    {
        m_backHeard.insert(k);
        if (value == 0)
            m_backAtRest.insert(k);
        return false;
    }
    if (!m_backAtRest.contains(k))
        return false;
    /* At most ONE value is ignored per replug (the e-stop rule: a bound stop
       is never lost for more than one press). That one, or the next 0 (a
       real release), turns the guard off: the press after it fires. */
    m_backAtRest.remove(k);
    if (value == 0)
        return false;
    qDebug() << "[ControlMap] stop value" << value << "ignored: the device's state dump after it came back";
    emit stateDumpIgnored(universe, quint32(k & 0xFFFFFFFF), tr("STOP"));
    return true;
}

QString ControlMap::stopDeviceMissing() const
{
    const Binding *b = binding(emergencyStop());
    if (b == nullptr || isKey(*b))
        return QString();
    InputOutputMap *iom = m_doc->inputOutputMap();
    if (iom == nullptr)
        return QString();
    if (iom->inputPatch(b->universe) != nullptr)
        return QString();
    Universe *uni = iom->universe(b->universe);
    if (uni != nullptr)
        for (const Universe::OfflinePatch &rec : uni->offlinePatches())
            if (rec.tag == Universe::InputPatchTag && !rec.uid.isEmpty())
                return tr("its device '%1' is not connected").arg(rec.uid);
    return tr("universe %1 has no input patched").arg(b->universe + 1);
}

void ControlMap::emergencyStop(const Binding &b, uchar value)
{
    // The rule (Branson, 2026-11-19): a bound stop is never lost for more than
    // one press, and an extra ALL OFF is better than a missed one. Two
    // clauses. (a) A value above 0 that follows a 0 (or the first one after a
    // load or a replug) fires. (b) Otherwise it fires when a second has
    // passed since the last ALL OFF this control sent: a held button that
    // keeps resending, or a fader moving, stops the show about once a second.
    // Different values with no 0 inside a second are a run that moves like a
    // fader: flagged loudly, never disarmed.
    const quint64 k = key(b.universe, b.channel);
    if (!isButtonControl(b.universe, b.channel))
    {
        // The profile says fader or knob: said, once per hold. It still
        // fires (an extra ALL OFF beats a missed one), under the same rule.
        say(k, tr("The emergency stop is bound to %1, which is a fader or knob: learn it again on a "
                  "button. It still stops the show, but not on every move.")
                   .arg(controlName(b.universe, b.channel)));
    }
    bool press = true;
    bool differs = false;
    auto it = m_estopHeld.find(k);
    if (it == m_estopHeld.end())
    {
        StopHold h;
        h.value = value;
        h.last.start();
        it = m_estopHeld.insert(k, h);
    }
    else
    {
        differs = movesLikeFader(it->released, it->last.elapsed(), it->value, value, m_estopDebounceMs);
        press = it->released || !it->lastFired.isValid() || it->lastFired.elapsed() >= m_estopDebounceMs;
        it->value = value;
        it->last.start();
        it->released = false;
    }
    // Different values with no 0 between and under a second apart: a fader.
    if (differs && !m_estopFlagged.contains(k))
    {
        m_estopFlagged.insert(k);
        emit blocked(tr("The emergency stop is bound to %1, which moves like a fader: learn it again on "
                        "a button. It still stops the show, but not on every move.")
                         .arg(controlName(b.universe, b.channel)));
        emit stopStateChanged();
    }
    if (!press)
        return;
    // The one ALL OFF path (ShowControl::allOff()); never held.
    if (m_doc->showControl()->allOff(ShowControl::RouteControlMap))
    {
        // The second's wait starts only when ALL OFF ran: a refused one
        // must not hold back the next.
        it->lastFired.start();
        emit fired(tr("ALL OFF"));
    }
}

bool ControlMap::press(const Binding &b, bool placeLive)
{
    // A computer key was checked where it is pressed (keyMayFire()).
    const bool may = placeLive && (isKey(b) || surfaceMayFire(b.target));
    auto notFired = [this, &b, placeLive]() {
        say(key(b.universe, b.channel),
            placeLive ? tr("Not fired: %1. %2").arg(targetName(b.target), refusalFor(b.target))
                      : tr("Not fired: %1 works only %2.").arg(targetName(b.target), placeName(b.place)));
    };
    switch (b.target.type)
    {
        case FunctionTarget:
        case HitTarget:
        {
            const quint32 fid = b.target.type == FunctionTarget ? b.target.id : feedbackFunction(b);
            const QString what = targetName(b.target);
            Function *f = fid == 0xFFFFFFFF ? nullptr : m_doc->function(fid);
            const quint32 hit = b.target.type == HitTarget ? b.target.id : 0xFFFFFFFF;
            // What is running can always be let go; only a start is held back.
            const bool running = f != nullptr && f->isRunning();
            /* Held, a hit stays up past its own time, until the release,
               whatever the control's mode. A Start only press while it is on
               starts its time again. */
            if (may && hit != 0xFFFFFFFF && b.mode != StopOnly && m_doc->showTree() != nullptr)
                m_doc->showTree()->holdHit(hit, QStringLiteral("map:%1").arg(key(b.universe, b.channel)));
            /* On, its effects' runs (Once, N times) over: the press plays them
               again, as a button's and the pad's do. Start only did nothing. */
            if (may && running && b.mode != StopOnly && m_doc->effectScriptRunner() != nullptr
                && m_doc->effectScriptRunner()->oneShotState(fid) == 1
                && m_doc->effectScriptRunner()->restartOneShots(fid))
            {
                emit fired(tr("Started %1").arg(what));
                return may;
            }
            switch (b.mode)
            {
                case Toggle:
                    if (may || running)
                        actOnFunction(fid, -1, what, hit);
                    else
                        notFired();
                    break;
                case StartOnly:
                    if (may)
                        actOnFunction(fid, 1, what, hit);
                    else
                        notFired();
                    break;
                case StopOnly:  actOnFunction(fid, 0, what); break;
                case Momentary:
                    if (!may)
                    {
                        notFired();
                    }
                    else if (f != nullptr && !f->isRunning())
                    {
                        m_heldStarted.insert(fid);
                        actOnFunction(fid, 1, what, hit);
                    }
                    else if (hit != 0xFFFFFFFF && m_doc->showTree()->isHitPlayingOut(hit))
                    {
                        // Tapped and still playing to its end: held again.
                        m_heldStarted.insert(fid);
                        m_doc->showTree()->pressHit(hit);
                    }
                    break;
            }
            return may;
        }
        case CueListTarget:
        case CueTarget:
        case CueListBackTarget:
            if (b.mode == StopOnly)
            {
                goList(b, true);
                return false;
            }
            if (!may)
            {
                notFired();
                return false;
            }
            goList(b, false);
            return true;
        case EmergencyStopTarget:
            break;
        case SubGoTarget:
        case FadeStopTarget:
        case BlackoutTarget:
        case BlindTarget:
        case FlashGroupTarget:
        case NextSongTarget:
        case PreviousSongTarget:
        case EditLiveStoreTarget:
        case ClearSelectionTarget:
        case TapTarget:
        case GroupLevelTarget:
        case EffectSpeedTarget:
        case EffectSizeTarget:
        case CycleTimelineTarget:
        case SpotterStatusTarget:
        case RecordCueTarget:
        case UpdateCueTarget:
        case DesignOperateTarget:
        case FireHitTarget:
            return placeLive && pressJob(b);
    }
    return false;
}

void ControlMap::release(const Binding &b)
{
    /* A held Blackout key's release lets go of its arming, whatever its mode
       (Q369); a Sub GO's lets go of the Flash hit it fired, whatever its mode. */
    if (b.target.type == BlackoutTarget || b.target.type == SubGoTarget || b.target.type == FireHitTarget)
    {
        releaseJob(b);
        return;
    }
    if (b.target.type == HitTarget && m_doc->showTree() != nullptr)
        m_doc->showTree()->letHit(b.target.id, QStringLiteral("map:%1").arg(key(b.universe, b.channel)));
    if (b.mode != Momentary)
        return;
    switch (b.target.type)
    {
        case FunctionTarget:
        case HitTarget:
        {
            const quint32 fid = b.target.type == FunctionTarget ? b.target.id : feedbackFunction(b);
            if (!m_heldStarted.remove(fid))
                break;
            /* A tap whose press and release arrive together: its start still
               waits for the next tick, so it is not running yet. It is let go
               of all the same (it stayed on before). */
            Function *f = m_doc->function(fid);
            // A hit plays out, however short the press: its fade in, its
            // Hold, an effect that runs once. Hazards and machinery stop now.
            if (b.target.type == HitTarget && m_doc->showTree() != nullptr
                && !m_doc->showTree()->hitStopsAtRelease(b.target.id))
            {
                m_doc->showTree()->playOutHit(b.target.id);
                break;
            }
            if (b.target.type == HitTarget && m_doc->showTree() != nullptr)
                m_doc->showTree()->releaseFiredHit(b.target.id);
            if (f != nullptr && !f->isRunning())
                f->stop(FunctionParent::controlMap());
            else
                actOnFunction(fid, 0, targetName(b.target));
            break;
        }
        case CueListTarget:
        case CueTarget:
            goList(b, true);
            break;
        case CueListBackTarget:     // Back is the press's; the release lets go of nothing
        case EmergencyStopTarget:
            break;
        case SubGoTarget:
        case FadeStopTarget:
        case BlackoutTarget:
        case BlindTarget:
        case FlashGroupTarget:
        case NextSongTarget:
        case PreviousSongTarget:
        case EditLiveStoreTarget:
        case ClearSelectionTarget:
        case TapTarget:
        case GroupLevelTarget:
        case EffectSpeedTarget:
        case EffectSizeTarget:
        case CycleTimelineTarget:
        case SpotterStatusTarget:
        case RecordCueTarget:
        case UpdateCueTarget:
        case DesignOperateTarget:
        case FireHitTarget:
            releaseJob(b);
            break;
    }
}

void ControlMap::actOnFunction(quint32 fid, int how, const QString &what, quint32 hitId)
{
    Function *f = fid == 0xFFFFFFFF ? nullptr : m_doc->function(fid);
    if (f == nullptr)
        return;
    const bool start = how < 0 ? !f->isRunning() : how > 0;
    if (start && !f->isRunning())
    {
        /* A hit fired in Design while a cue is in edit on stage: over that
           cue, as a preview. For real it would play underneath, unseen. */
        ShowTreeController *st = m_doc->showTree();
        if (hitId != 0xFFFFFFFF && st != nullptr && st->fireHitOverPreview(hitId))
        {
            emit fired(tr("%1 is on, over the cue in preview").arg(what));
            return;
        }
        f->start(m_doc->masterTimer(), FunctionParent::controlMap());
        emit fired(tr("Started %1").arg(what));
    }
    else if (!start && f->isRunning())
    {
        f->stop(FunctionParent::controlMap());
        emit fired(tr("Stopped %1").arg(what));
    }
}

Chaser *ControlMap::targetChaser(const Binding &b, int *step, int *subCue) const
{
    if (step != nullptr)
        *step = -1;
    if (subCue != nullptr)
        *subCue = -1;
    ShowTreeController *st = m_doc->showTree();
    if (st == nullptr || !isListType(b.target.type))
        return nullptr;
    // A cue bound and then made a sub-cue (Make Sub-cues): GO plays its
    // cue's step at that sub-cue, as /go 4.2 does.
    quint32 parent = 0xFFFFFFFF;
    const bool sub = b.target.type == CueTarget && st->isSubCue(b.target.id, &parent);
    const ShowTree::CueList *list = b.target.type != CueTarget ? st->cueList(b.target.id)
                                                               : st->listOfCue(sub ? parent : b.target.id);
    if (list == nullptr || list->chaser == ShowTree::invalidId())
        return nullptr;
    Chaser *chaser = qobject_cast<Chaser *>(m_doc->function(list->chaser));
    if (chaser == nullptr || b.target.type != CueTarget)
        return chaser;

    const ShowTree::Cue *c = st->cue(sub ? parent : b.target.id);
    // A cue with sub-cues plays their chaser as its step.
    const ShowTree::CueList *subs = c == nullptr ? nullptr : st->cueList(st->subCueList(c->id));
    const quint32 fid = subs != nullptr ? subs->chaser : c != nullptr ? c->collection : ShowTree::invalidId();
    int at = -1;
    for (int i = 0; c != nullptr && i < chaser->stepsCount(); ++i)
    {
        if (chaser->stepAt(i) != nullptr && chaser->stepAt(i)->fid == fid)
        {
            at = i;
            break;
        }
    }
    if (step != nullptr)
        *step = at;
    if (!sub)
        return chaser;
    // A sub-cue the list no longer holds: nothing to GO.
    const ShowTree::CueList *own = st->listOfCue(b.target.id);
    const int index = own == nullptr ? -1 : own->indexOf(b.target.id);
    if (index < 0)
        return nullptr;
    if (subCue != nullptr)
        *subCue = index;
    return chaser;
}

void ControlMap::goList(const Binding &b, bool stop)
{
    int step = -1, subCue = -1;
    Chaser *chaser = targetChaser(b, &step, &subCue);
    if (chaser == nullptr)
        return;

    ShowControl::Request r;
    r.chaser = chaser->id();
    const bool back = b.target.type == CueListBackTarget;
    r.command = stop ? ShowControl::Stop : back ? ShowControl::Back : ShowControl::Go;
    if (!stop && b.target.type == CueTarget)
    {
        if (step < 0)
            return;
        if (subCue >= 0 && subCue >= chaser->subCueCount(step))
            return;
        r.cue = ShowControl::cueName(chaser, step, subCue);
    }
    // The console's one run path (docs/design/RUN_COMMANDS.md).
    if (m_doc->showControl()->run(r, ShowControl::RouteControlMap))
    {
        if (back && !stop)
            emit fired(targetName(b.target));       // "Back: Act 1"
        else
            emit fired(tr("%1 %2").arg(stop ? tr("Stop") : tr("GO"),
                                       targetName(back ? cueList(b.target.id) : b.target)));
    }
}

/*****************************************************************************
 * Places
 *****************************************************************************/

QString ControlMap::placeScopeToString(PlaceScope scope)
{
    switch (scope)
    {
        case Everywhere:      return QStringLiteral("Global");
        case ProductionPlace: return QStringLiteral("Production");
        case ListPlace:       return QStringLiteral("List");
        case CuePlace:        return QStringLiteral("Cue");
        case SectionPlace:    return QStringLiteral("Section");
        case NewerPlace:      break;      // saved as it was loaded
    }
    return QString();
}

int ControlMap::placeRank(PlaceScope scope)
{
    /* Q425: cue > layer > song > list > production > effect > everywhere.
       The layer (5) and the effect (1) are Part B's; their ranks are kept
       free so adding them changes no other place's. */
    switch (scope)
    {
        case Everywhere:      return 0;
        case ProductionPlace: return 2;
        case ListPlace:       return 3;
        case SectionPlace:    return 4;
        case CuePlace:        return 6;
        case NewerPlace:      return 7;
    }
    return 0;
}

ControlMap::PlaceScope ControlMap::stringToPlaceScope(const QString &str)
{
    if (str == QLatin1String("Global"))
        return Everywhere;
    if (str == QLatin1String("Production"))
        return ProductionPlace;
    if (str == QLatin1String("List"))
        return ListPlace;
    if (str == QLatin1String("Cue"))
        return CuePlace;
    if (str == QLatin1String("Section"))
        return SectionPlace;
    /* A place a later build has (phase 4: a layer, an effect): never read
       as everywhere -- a trigger meant for one cue would fire all show. */
    return NewerPlace;
}

bool ControlMap::placeExists(const Place &place) const
{
    ShowTreeController *st = m_doc->showTree();
    switch (place.scope)
    {
        case Everywhere:
            return true;
        case ProductionPlace:
            return st != nullptr && st->production(place.id) != nullptr;
        case ListPlace:
            return st != nullptr && st->cueList(place.id) != nullptr;
        case CuePlace:
            return st != nullptr && st->cue(place.id) != nullptr;
        case SectionPlace:
            return ShowTree::songPlaces() && st != nullptr && st->songExists(place.id, place.song);
        case NewerPlace:
            return false;
    }
    return false;
}

bool ControlMap::isPlaceLive(const Place &place) const
{
    if (place.scope == Everywhere)
        return true;
    if (place.scope == NewerPlace)
        return false;       // disarmed: this build cannot tell when it is live
    ShowTreeController *st = m_doc->showTree();
    if (st == nullptr)
        return false;
    switch (place.scope)
    {
        case ProductionPlace:
            if (st->production(place.id) == nullptr)
                return false;
            break;
        case ListPlace:
            if (st->cueList(place.id) == nullptr)
                return false;
            break;
        case CuePlace:
            if (st->cue(place.id) == nullptr)
                return false;
            break;
        case SectionPlace:
            if (!ShowTree::songPlaces() || !st->songExists(place.id, place.song))
                return false;
            break;
        case Everywhere:
        case NewerPlace:
            break;
    }
    // The hits' own rule: the one answer for "is this place live".
    if (placeRuns(place))
        return true;
    if (m_doc->mode() == Doc::Operate)
        return false;
    // Design: also while it is what you are looking at (CONTROL_SCOPES §6.4).
    // A hit of it picked is looking at it too: its own key was dark, and fired nothing.
    for (const Target &t : lookedAt())
        if (t.type == HitTarget)
        {
            quint32 of = 0xFFFFFFFF;
            QString song;
            const ShowTree::HitScope hs = st->hitScope(t.id, &of, &song);
            if (of == 0xFFFFFFFF || of != place.id)
                continue;
            if ((place.scope == CuePlace && hs == ShowTree::HitScope::Cue)
                || (place.scope == ListPlace && hs == ShowTree::HitScope::List)
                || (place.scope == SectionPlace && hs == ShowTree::HitScope::Section && song == place.song))
                return true;
        }
    switch (place.scope)
    {
        case CuePlace:
            return isCueSelected(place.id);
        case ListPlace:
            return place.id == runList() || lookedAt().contains(cueList(place.id));
        case SectionPlace:
        {
            // Its section row, or a cue of it, selected; or the Run tab's list standing by in it.
            if (m_selectedSongs.contains(place))
                return true;
            for (const Target &t : lookedAt())
                if (t.type == CueTarget && songOfCue(t.id) == place)
                    return true;
            return runListOnSong(place);
        }
        default:
            break;
    }
    return false;
}

bool ControlMap::isCueSelected(quint32 cueId) const
{
    if (lookedAt().contains(cue(cueId)))
        return true;
    // A sub-cue of it: the cue's hits are on over its sub-cues too, as in a run.
    const ShowTreeController *st = m_doc->showTree();
    for (const Target &t : lookedAt())
        if (t.type == CueTarget && st != nullptr)
            if (const ShowTree::CueList *l = st->listOfCue(t.id))
                if (l->isSubCues() && l->subOf == cueId)
                    return true;
    return false;
}

bool ControlMap::placeRuns(const Place &place) const
{
    ShowTreeController *st = m_doc->showTree();
    if (place.scope == Everywhere)
        return true;
    if (st == nullptr || place.scope == NewerPlace)
        return false;
    ShowTree::HitScope hs = ShowTree::HitScope::Global;
    switch (place.scope)
    {
        case ProductionPlace: hs = ShowTree::HitScope::Production; break;
        case ListPlace:       hs = ShowTree::HitScope::List; break;
        case CuePlace:        hs = ShowTree::HitScope::Cue; break;
        case SectionPlace:    hs = ShowTree::HitScope::Section; break;
        case Everywhere:
        case NewerPlace:
            break;
    }
    return st->isHitPlaceLive(hs, place.id, place.song);
}

ControlMap::Place ControlMap::songOfCue(quint32 cueId) const
{
    ShowTreeController *st = m_doc->showTree();
    quint32 list = 0xFFFFFFFF;
    QString key;
    if (st == nullptr || !st->songOfCue(cueId, &list, &key))
        return Place();
    return inSong(list, key);
}

bool ControlMap::runListOnSong(const Place &place) const
{
    ShowTreeController *st = m_doc->showTree();
    ShowControl *sc = m_doc->showControl();
    if (st == nullptr || sc == nullptr || place.scope != SectionPlace || place.id != runList())
        return false;
    Chaser *chaser = targetChaser(Binding(0, 0, cueList(place.id)));
    if (chaser == nullptr)
        return false;
    const int step = chaser->isRunning() ? chaser->currentStepIndex() : sc->standbyStep(chaser);
    if (step < 0)
        return false;
    const quint32 at = st->cueOfStep(place.id, step);
    return at != 0xFFFFFFFF && songOfCue(at) == place;
}

bool ControlMap::holdsControl(const Binding &b) const
{
    if (b.target.type == EmergencyStopTarget || !isPlaceLive(b.place))
        return false;
    /* A game pad's own control (a show from Windows, where pad buttons are
       free; a hand edit): its Run map's, never a one-press show trigger
       here -- no arm, no safety (Q324, Q439). Kept, never armed. */
    if (!padControlReason(b).isEmpty())
        return false;
    if (!deskBlockReason(b).isEmpty())
        return false;
    // A show list's GO on the control: never shadowed (Q423), this one is kept and disarmed.
    if (!shadowReason(b).isEmpty())
        return false;
    // The board's Shift or a stop-chord key (A4): kept, never armed.
    if (!boardKeyReason(b).isEmpty())
        return false;
    // Its song moved where another trigger is, and its list had one too: kept, never armed.
    if (m_heldSongs.contains(targetKey(b.target)))
        return false;
    // A hit only while it may fire itself: learned at a place wider than
    // its own, it does not take the control from a wider trigger that would.
    return b.target.type != HitTarget || surfaceMayFire(b.target);
}

QString ControlMap::deskBlockReason(const Binding &b) const
{
    const DeskRecord *desk = m_doc->deskRecord();
    if (desk == nullptr || isKey(b) || isPad(b))
        return QString();
    // Q309: on a control that is static here, the desk wins; kept, never armed.
    DeskRecord::Role role = DeskRecord::Stop;
    if (desk->isDeskControl(b.universe, b.channel, &role))
    {
        if (b.target.type == EmergencyStopTarget && role == DeskRecord::Stop)
            return tr("the same control as this computer's STOP, which stops the show itself");
        return tr("blocked on this computer: %1 is this computer's %2")
            .arg(controlName(b.universe, b.channel), DeskRecord::roleName(role));
    }
    // Q431/Q433: this computer's console job is on it -- the same job (silent) or another (blocked).
    if (const Binding *dj = deskJobAt(key(b.universe, b.channel)))
    {
        if (dj->target == b.target)
            return tr("the same as this computer's %1 on %2: it acts once, as this computer's")
                .arg(targetName(dj->target), controlName(b.universe, b.channel));
        return tr("blocked on this computer: %1 is this computer's %2")
            .arg(controlName(b.universe, b.channel), targetName(dj->target));
    }
    /* Q314: the show's own GO of the Run tab's list is a fallback, armed
       only while this computer has no GO of its own. */
    if (b.target.type == CueListTarget && b.mode != StopOnly && b.place.scope == Everywhere
        && desk->isLive(DeskRecord::Go) && b.target.id == runList())
        return tr("not used on this computer: its desk has a GO (the show's GO is the fallback)");
    return QString();
}

bool ControlMap::goShadows(const Target &go, const Place &goPlace, const Target &other, const Place &otherPlace) const
{
    if (!isGoOrBack(go.type) || go == other || other.type == EmergencyStopTarget)
        return false;
    // Never armed, so never in the way (and never kept from a control).
    if (goPlace.scope == NewerPlace || otherPlace.scope == NewerPlace)
        return false;
    // The same place: a GO never steps through with anything.
    if (goPlace == otherPlace)
        return true;
    // Wider than the GO: the GO has the control wherever its place is live.
    if (placeRank(otherPlace.scope) < placeRank(goPlace.scope))
        return false;
    /* Not wider: in the way whenever the two can be live at once -- the
       GO's own list's places (its cues, songs, the list, its production),
       and another list's too, since two lists can run together. Only two
       places of one list that exclude each other (two cues, a cue of
       another song) never are. */
    return mayBeLiveTogether(goPlace, otherPlace);
}

bool ControlMap::mayBeLiveTogether(const Place &a, const Place &b) const
{
    // A cue's or a song's list (a sub-cue's: its cue's).
    auto listOf = [this](const Place &p, quint32 *list) {
        if (p.scope == CuePlace)
            *list = listOfCueId(p.id);
        else if (p.scope == SectionPlace)
            *list = p.id;
        else
            return false;
        return *list != 0xFFFFFFFF;
    };
    quint32 la = 0xFFFFFFFF, lb = 0xFFFFFFFF;
    if (!listOf(a, &la) || !listOf(b, &lb) || la != lb)
        return true;
    // One list has one live cue: two of its places are live together only one inside the other.
    return isPlaceWithin(a, b) || isPlaceWithin(b, a);
}

QString ControlMap::placeRefusal(const Target &target, const Place &place) const
{
    const Binding *b = binding(target);
    if (b == nullptr)
        return QString();
    for (int i : m_byControl.value(key(b->universe, b->channel)))
    {
        const Binding &e = m_bindings.at(i);
        if (e.target == target)
            continue;
        if (goShadows(e.target, e.place, target, place))
            return goRuleText(e);
        if (goShadows(target, place, e.target, e.place))
        {
            Binding moved = *b;
            moved.place = place;
            return goRuleText(moved);
        }
    }
    return QString();
}

QString ControlMap::goRuleText(const Binding &go) const
{
    QString what = targetName(go.target);
    ShowTreeController *st = m_doc->showTree();
    const bool list = go.target.type == CueListTarget || go.target.type == CueListBackTarget;
    if (const ShowTree::CueList *l = st == nullptr || !list ? nullptr : st->cueList(go.target.id))
        what = go.target.type == CueListBackTarget ? tr("Back of %1").arg(l->name) : tr("GO of %1").arg(l->name);
    return tr("%1 is %2 %3. A control that GOes can't also do something else in one cue, song or list: "
              "pick another control.").arg(controlName(go.universe, go.channel), what, placeName(go.place));
}

QString ControlMap::shadowReason(const Binding &b) const
{
    if (b.target.type == EmergencyStopTarget)
        return QString();
    const quint64 k = key(b.universe, b.channel);
    for (int i : m_byControl.value(k))
    {
        if (m_bindings.at(i).target != b.target)
            continue;
        const QHash<int, int> shadowed = shadowedOn(k);
        const auto it = shadowed.constFind(i);
        return it == shadowed.constEnd() ? QString() : goRuleText(m_bindings.at(it.value()));
    }
    return QString();
}

QHash<int, int> ControlMap::shadowedOn(quint64 k) const
{
    const QList<int> on = m_byControl.value(k);
    // Kept from the control for another reason: never in anyone's way.
    QSet<int> out;
    for (int i : on)
    {
        const Binding &b = m_bindings.at(i);
        if (b.target.type == EmergencyStopTarget || b.place.scope == NewerPlace || !boardKeyReason(b).isEmpty()
            || !deskBlockReason(b).isEmpty() || m_heldSongs.contains(targetKey(b.target)))
            out.insert(i);
    }
    QHash<int, int> shadowed;
    for (int pass = 0; pass <= on.count(); ++pass)
    {
        QHash<int, int> next;
        for (int i : on)
        {
            if (out.contains(i))
                continue;
            const Binding &b = m_bindings.at(i);
            for (int j : on)
            {
                // Only an armed GO is in anyone's way.
                if (j == i || out.contains(j) || shadowed.contains(j))
                    continue;
                const Binding &g = m_bindings.at(j);
                if (!goShadows(g.target, g.place, b.target, b.place))
                    continue;
                // Two GO-class triggers in each other's way: the first in the table keeps the control.
                if (isGoOrBack(b.target.type) && goShadows(b.target, b.place, g.target, g.place) && i < j)
                    continue;
                next.insert(i, j);
                break;
            }
        }
        if (QSet<int>(next.keyBegin(), next.keyEnd()) == QSet<int>(shadowed.keyBegin(), shadowed.keyEnd()))
            return next;
        shadowed = next;
    }
    return shadowed;
}

ControlMap::BoardKey ControlMap::boardKeyOf(quint32 universe, quint32 channel, QString *board, QString *words) const
{
    if (isComputerControl(universe))
        return NoBoardKey;
    InputOutputMap *iom = m_doc->inputOutputMap();
    InputPatch *ip = iom != nullptr ? iom->inputPatch(universe) : nullptr;
    if (ip == nullptr || ip->profileName().isEmpty())
        return NoBoardKey;
    // What each profile's layout says, read once (a map draws a whole board at a time).
    struct Keys
    {
        quint32 shift = 0xFFFFFFFF;
        QList<quint32> chord;
        QString name;
        QString words;
    };
    static QHash<QString, Keys> cache;
    auto it = cache.constFind(ip->profileName());
    if (it == cache.constEnd())
    {
        const SurfaceLayout l = SurfaceLayout::forProfile(ip->profileName());
        Keys k;
        if (l.isValid())
        {
            k.shift = l.shiftChannel();
            if (l.stopChord().size() == 2)
                k.chord = l.stopChord();
            k.name = l.name();
            k.words = l.guardedStopWords();
        }
        it = cache.insert(ip->profileName(), k);
    }
    if (board != nullptr)
        *board = it->name;
    if (words != nullptr)
        *words = it->words;
    if (it->shift != 0xFFFFFFFF && channel == it->shift)
        return ShiftKey;
    if (it->chord.contains(channel))
        return ChordKey;
    return NoBoardKey;
}

QString ControlMap::boardKeyReason(const Binding &b) const
{
    if (isKey(b) || isPad(b) || b.target.type == EmergencyStopTarget || b.desk)
        return QString();
    QString board, words;
    switch (boardKeyOf(b.universe, b.channel, &board, &words))
    {
        case ShiftKey:
            return tr("%1 is the %2's Shift: it is held with STOP, GO and the Shift+ jobs, so a trigger there "
                      "never fires. Learn it on another key.").arg(controlName(b.universe, b.channel), board);
        case ChordKey:
            return words.isEmpty()
                ? tr("%1 is part of the %2's stop: a trigger there never fires. Learn it on another key.")
                      .arg(controlName(b.universe, b.channel), board)
                : tr("%1 is part of the %2's stop (%3 together): a trigger there never fires. Learn it on "
                     "another key.").arg(controlName(b.universe, b.channel), board, words);
        case NoBoardKey:
            break;
    }
    return QString();
}

QList<QPair<ControlMap::Binding, QString>> ControlMap::boardKeyBlocked() const
{
    QList<QPair<Binding, QString>> out;
    for (const Binding &b : m_bindings)
    {
        const QString why = boardKeyReason(b);
        if (!why.isEmpty())
            out << qMakePair(b, why);
    }
    return out;
}

QList<QPair<ControlMap::Binding, QString>> ControlMap::goShadowed() const
{
    QList<QPair<Binding, QString>> out;
    for (const Binding &b : m_bindings)
    {
        const QString why = shadowReason(b);
        if (!why.isEmpty())
            out << qMakePair(b, why);
    }
    return out;
}

QList<ControlMap::HereLine> ControlMap::controlsHere(const Place &here) const
{
    QList<HereLine> out;
    if (here.scope == Everywhere || here.scope == NewerPlace || !placeExists(here))
        return out;
    auto kind = [](PlaceScope scope) {
        switch (scope)
        {
            case CuePlace:        return tr("cue");
            case SectionPlace:    return tr("song");
            case ListPlace:       return tr("cue list");
            case ProductionPlace: return tr("production");
            case Everywhere:
            case NewerPlace:
                break;
        }
        return QString();
    };
    QSet<quint64> controls;
    for (const Binding &b : m_bindings)
    {
        if (b.target.type == EmergencyStopTarget || b.place.scope == Everywhere || b.place.scope == NewerPlace)
            continue;
        if (b.place != here && !isPlaceWithin(here, b.place))
            continue;
        HereLine line;
        line.binding = b;
        line.text = tr("%1 · %2").arg(controlName(b.universe, b.channel), targetName(b.target));
        if (b.place != here)
            line.text = tr("%1 (%2)").arg(line.text, kind(b.place.scope));
        out << line;
        controls.insert(key(b.universe, b.channel));
    }
    // What those controls do everywhere else: taken from it here.
    for (const Binding &b : m_bindings)
    {
        if (b.place.scope != Everywhere || b.target.type == EmergencyStopTarget
            || !controls.contains(key(b.universe, b.channel)))
            continue;
        HereLine line;
        line.binding = b;
        line.text = tr("%1 · %2 (everywhere, except here)").arg(controlName(b.universe, b.channel),
                                                               targetName(b.target));
        out << line;
    }
    return out;
}

QList<QPair<ControlMap::Binding, QString>> ControlMap::deskBlocked() const
{
    QList<QPair<Binding, QString>> out;
    for (const Binding &b : m_bindings)
    {
        // An old show's copy of this computer's own job there: silent, never listed (Q433).
        if (isSameAsDeskJob(b))
            continue;
        const QString why = deskBlockReason(b);
        if (!why.isEmpty())
            out << qMakePair(b, why);
    }
    return out;
}

quint32 ControlMap::listOfCueId(quint32 cueId) const
{
    ShowTreeController *st = m_doc->showTree();
    if (st == nullptr)
        return 0xFFFFFFFF;
    // A sub-cue (a cue made one after it was bound): its cue's list.
    quint32 parent = 0xFFFFFFFF;
    const ShowTree::CueList *l = st->listOfCue(st->isSubCue(cueId, &parent) ? parent : cueId);
    return l == nullptr ? quint32(0xFFFFFFFF) : l->id;
}

bool ControlMap::isRunListPlace(const Place &place) const
{
    ShowTreeController *st = m_doc->showTree();
    const quint32 run = runList();
    if (st == nullptr || run == 0xFFFFFFFF)
        return false;
    switch (place.scope)
    {
        case Everywhere:
            return true;
        case ProductionPlace:
        {
            quint32 prod = 0xFFFFFFFF;
            return st->cueList(run, &prod) != nullptr && prod == place.id;
        }
        case ListPlace:
            return place.id == run;
        case CuePlace:
            return listOfCueId(place.id) == run;
        case SectionPlace:
            return place.id == run;
        case NewerPlace:
            return false;
    }
    return false;
}

bool ControlMap::isPlaceWithin(const Place &inner, const Place &outer) const
{
    if (outer.scope == Everywhere)
        return true;
    if (placeRank(inner.scope) < placeRank(outer.scope))
        return false;
    if (inner == outer)
        return true;
    if (inner.scope == NewerPlace || outer.scope == NewerPlace)
        return false;
    ShowTreeController *st = m_doc->showTree();
    if (st == nullptr)
        return false;
    quint32 list = 0xFFFFFFFF;
    switch (inner.scope)
    {
        case CuePlace:
        {
            quint32 parent = 0xFFFFFFFF;
            if (outer.scope == CuePlace)
                return st->isSubCue(inner.id, &parent) && parent == outer.id;
            // A cue is in its song (a sub-cue: its cue's song).
            if (outer.scope == SectionPlace)
                return songOfCue(inner.id) == outer;
            list = listOfCueId(inner.id);
            break;
        }
        case SectionPlace:
            if (outer.scope == SectionPlace)
                return false;           // another song
            list = inner.id;
            break;
        case ListPlace:
            list = inner.id;
            break;
        default:
            return false;
    }
    if (list == 0xFFFFFFFF)
        return false;
    if (outer.scope == ListPlace)
        return list == outer.id;
    quint32 prod = 0xFFFFFFFF;
    return outer.scope == ProductionPlace && st->cueList(list, &prod) != nullptr && prod == outer.id;
}

QList<ControlMap::Binding> ControlMap::armedOn(quint32 universe, quint32 channel) const
{
    // This computer's console job has the control alone (Q309): one press, one action.
    if (universe != KeyboardUniverse)
        if (const Binding *dj = deskJobAt(key(universe, channel)))
            return QList<Binding>() << *dj;
    QList<Binding> live;
    int best = -1;
    /* A show list's GO or Back that is live on the control wins the press,
       whatever else is armed there (Q423): GOs and Backs first. */
    QList<int> holding;
    bool goLive = false;
    for (int i : m_byControl.value(key(universe, channel)))
        if (holdsControl(m_bindings.at(i)))
        {
            holding << i;
            goLive = goLive || isGoOrBack(m_bindings.at(i).target.type);
        }
    for (int i : std::as_const(holding))
    {
        const Binding &b = m_bindings.at(i);
        if (goLive && !isGoOrBack(b.target.type))
            continue;
        const int rank = placeRank(b.place.scope);
        if (rank > best)
        {
            live.clear();
            best = rank;
        }
        if (rank == best)
            live << b;
    }
    if (live.count() < 2)
        return live;
    /* Only those at one place step through (Q303). Two places of one scope
       live together (two lists' cues, two running lists): the run list's
       has the control, else the first in the table -- never each press
       the next, which nobody chose. */
    /* What plays now first (in Design a selected cue is live too, beside
       the running one: the running list's current cue has it), then the
       run list's, then the first in the table. */
    Place chosen = live.first().place;
    bool found = false;
    for (int pass = 0; pass < 3 && !found; ++pass)
        for (const Binding &b : std::as_const(live))
        {
            const bool runs = placeRuns(b.place);
            const bool run = isRunListPlace(b.place);
            if ((pass == 0 && runs && run) || (pass == 1 && runs) || (pass == 2 && run))
            {
                chosen = b.place;
                found = true;
                break;
            }
        }
    QList<Binding> out;
    for (const Binding &b : std::as_const(live))
        if (b.place == chosen)
            out << b;
    return out;
}

const ControlMap::Binding *ControlMap::refusedHitOn(quint64 k) const
{
    for (int i : m_byControl.value(k))
    {
        const Binding &b = m_bindings.at(i);
        if (b.target.type == HitTarget && isPlaceLive(b.place) && !surfaceMayFire(b.target))
            return &b;
    }
    return nullptr;
}

bool ControlMap::isArmedOnControl(const Binding &b) const
{
    for (const Binding &a : armedOn(b.universe, b.channel))
        if (a.target == b.target)
            return true;
    return false;
}

bool ControlMap::pick(quint64 k, Binding *out, bool advance) const
{
    const QList<Binding> tier = armedOn(quint32(k >> 32), quint32(k & 0xFFFFFFFF));
    if (tier.isEmpty())
        return false;
    if (tier.count() == 1)
    {
        *out = tier.first();
        return true;
    }
    // Several at one place: each press the next (Q303, as a VC button's hits).
    QList<Target> targets;
    for (const Binding &b : tier)
        targets << b.target;
    // The turn of this place on the control, kept while another place has it.
    const QString pk = placeKey(tier.first().place);
    QHash<QString, QPair<QList<Target>, int>> &turns = m_step[k];
    auto it = turns.find(pk);
    if (it == turns.end() || it->first != targets)
        it = turns.insert(pk, qMakePair(targets, 0));
    *out = tier.at(it->second % tier.count());
    if (advance)
        it->second = (it->second + 1) % tier.count();
    return true;
}

const ControlMap::Binding *ControlMap::runningOn(quint64 k) const
{
    const Binding *best = nullptr;
    for (int i : m_byControl.value(k))
    {
        const Binding &b = m_bindings.at(i);
        // The stop, a trigger at a newer version's place, and one kept from
        // its control (a GO has it, the board's Shift or chord key): nothing at all.
        if (b.target.type == EmergencyStopTarget || b.place.scope == NewerPlace)
            continue;
        if (!boardKeyReason(b).isEmpty() || !shadowReason(b).isEmpty() || m_heldSongs.contains(targetKey(b.target)))
            continue;
        const quint32 fid = feedbackFunction(b);
        const Function *f = fid == 0xFFFFFFFF ? nullptr : m_doc->function(fid);
        if (f == nullptr || !f->isRunning())
            continue;
        if (best == nullptr || placeRank(b.place.scope) > placeRank(best->place.scope))
            best = &b;
    }
    return best;
}

QString ControlMap::placeName(const Place &place) const
{
    ShowTreeController *st = m_doc->showTree();
    switch (place.scope)
    {
        case Everywhere:
            return tr("everywhere");
        case ProductionPlace:
        {
            const ShowTree::Production *p = st == nullptr ? nullptr : st->production(place.id);
            return p == nullptr ? tr("in a production that is gone") : tr("in production %1").arg(p->name);
        }
        case ListPlace:
        {
            const ShowTree::CueList *l = st == nullptr ? nullptr : st->cueList(place.id);
            return l == nullptr ? tr("in a cue list that is gone") : tr("in cue list %1").arg(l->name);
        }
        case CuePlace:
        {
            const ShowTree::CueList *l = st == nullptr ? nullptr : st->listOfCue(place.id);
            if (l == nullptr)
                return tr("in a cue that is gone");
            return tr("in cue %1").arg(st->cueLabel(*l, l->indexOf(place.id)));
        }
        case SectionPlace:
            return st == nullptr ? tr("in a song that is gone") : st->songPlace(place.id, place.song);
        case NewerPlace:
            return tr("in a place from a newer version");
    }
    return QString();
}

QString ControlMap::placesText(const QList<Binding> &bindings) const
{
    // Grouped by place, widest first; a place's own in the given order.
    QList<Binding> sorted;
    for (const Binding &b : bindings)
        if (b.target.type != EmergencyStopTarget)
            sorted << b;
    std::stable_sort(sorted.begin(), sorted.end(), [](const Binding &a, const Binding &b) {
        return placeRank(a.place.scope) < placeRank(b.place.scope);
    });
    QStringList groups;
    for (int i = 0; i < sorted.count();)
    {
        QStringList names;
        const Place at = sorted.at(i).place;
        int j = i;
        for (; j < sorted.count() && sorted.at(j).place == at; ++j)
            names << targetName(sorted.at(j).target);
        // Same scope, another place (two cues): its own group.
        QString group = names.count() > 1
                ? tr("%1 %2 (each press the next)").arg(names.join(QStringLiteral(" / ")), placeName(at))
                : tr("%1 %2").arg(names.first(), placeName(at));
        groups << group;
        i = j;
    }
    if (groups.isEmpty())
        return QString();
    if (groups.count() == 1)
        return groups.first();
    // "A everywhere, except B in cue 2.3, C in cue 3.1"
    return tr("%1, except %2").arg(groups.first(), groups.mid(1).join(QStringLiteral(", ")));
}

ControlMap::Place ControlMap::placeOfHit(quint32 hitId) const
{
    ShowTreeController *st = m_doc->showTree();
    if (st == nullptr || st->cue(hitId) == nullptr)
        return Place();
    quint32 of = 0xFFFFFFFF;
    QString song;
    switch (st->hitScope(hitId, &of, &song))
    {
        case ShowTree::HitScope::Global:
            return Place();
        case ShowTree::HitScope::Section:
            // Songs off: a file's song hit never fires; its trigger is offered nothing narrower than its list.
            return ShowTree::songPlaces() ? inSong(of, song) : inList(of);
        case ShowTree::HitScope::Cue:
            return inCue(of);
        case ShowTree::HitScope::List:
            return inList(of);
        case ShowTree::HitScope::Production:
        {
            quint32 prod = 0xFFFFFFFF;
            if (const ShowTree::CueList *l = st->listOfCue(hitId))
                st->cueList(l->id, &prod);
            return prod == 0xFFFFFFFF ? Place() : inProduction(prod);
        }
    }
    return Place();
}

void ControlMap::slotTreeChanged()
{
    // A show loading edits the tree thousands of times, before its
    // triggers are in: Doc::loaded checks them once it is all there.
    if (m_doc->loadStatus() == Doc::Loading)
        return;
    /* A new step (an edit, not its Undo or Redo: those take back the
       triggers' places with the step, attachToLastStep()) is told what the
       fix-up does to them. */
    ShowTreeController *st = m_doc->showTree();
    const quint64 stamp = st != nullptr ? st->undoStamp() : 0;
    const bool fresh = stamp > m_stampSeen;
    m_stampSeen = qMax(m_stampSeen, stamp);
    fixPlaces(fresh);
}

bool ControlMap::PlaceEntry::operator==(const PlaceEntry &o) const
{
    if (place != o.place || place.anchor != o.place.anchor || place.scheme != o.place.scheme)
        return false;
    if (widened != o.widened || (widened && (was.from != o.was.from || was.to != o.was.to)))
        return false;
    return held == o.held;
}

ControlMap::PlaceEntry ControlMap::placeEntry(const Binding &b) const
{
    PlaceEntry e;
    e.place = b.place;
    const auto w = m_widened.constFind(targetKey(b.target));
    e.widened = w != m_widened.constEnd();
    if (e.widened)
        e.was = *w;
    const auto h = m_heldSongs.constFind(targetKey(b.target));
    e.held = h != m_heldSongs.constEnd();
    if (e.held)
        e.heldSong = *h;
    return e;
}

void ControlMap::restorePlaces(const QHash<quint64, PlaceChange> &changes, bool back)
{
    QList<QPair<quint32, quint32>> controls;
    /* Which bindings match first, then change them: a hit on RT and on a
       board control (Q440) shares its place's notes, which the first one
       changed would hide from the second. */
    QList<int> match;
    for (int i = 0; i < m_bindings.count(); ++i)
    {
        const Binding &b = m_bindings.at(i);
        const auto it = changes.constFind(targetKey(b.target));
        if (it == changes.constEnd())
            continue;
        // Changed since (by hand, another step): left as it is.
        if (placeEntry(b) == (back ? it->after : it->before))
            match << i;
    }
    for (int i : std::as_const(match))
    {
        Binding &b = m_bindings[i];
        const quint64 tk = targetKey(b.target);
        const auto it = changes.constFind(tk);
        const PlaceEntry &to = back ? it->before : it->after;
        b.place = to.place;
        if (to.widened)
            m_widened.insert(tk, to.was);
        else
            m_widened.remove(tk);
        if (to.held)
            m_heldSongs.insert(tk, to.heldSong);
        else
            m_heldSongs.remove(tk);
        controls << qMakePair(b.universe, b.channel);
    }
    if (controls.isEmpty())
        return;
    m_step.clear();
    rebuild();
    updateConnections();
    m_doc->setModified();
    emit bindingsChanged();
    for (const QPair<quint32, quint32> &c : std::as_const(controls))
        sendControlLamp(c.first, c.second, true);
}

bool ControlMap::resolveSong(const Place &place, Place *out, const QList<quint32> *cues) const
{
    ShowTreeController *st = m_doc->showTree();
    if (st == nullptr || place.scope != SectionPlace || st->cueList(place.id) == nullptr)
        return false;
    // An old file's song (no anchor yet): by its key, once; the anchor is taken then.
    if (place.anchor == 0xFFFFFFFF)
    {
        if (!st->songExists(place.id, place.song))
            return false;
        *out = place;
        return true;
    }
    // Another scheme makes other songs (rekeySections() keeps none across one).
    if (place.scheme >= 0 && place.scheme != int(st->listNumbering(place.id)))
        return false;
    /* Its anchor cue deleted: the song is the one a cue of it (@a cues, as
       it was when last found) is in now -- never a song by its number alone
       (a new song with that number is another song). The anchor is taken
       again from it. Once held, only the anchor brings it back. */
    quint32 by = place.anchor;
    const ShowTree::CueList *in = st->listOfCue(place.anchor);
    if (in == nullptr || in->id != place.id)
    {
        by = 0xFFFFFFFF;
        for (int k = 0; cues != nullptr && k < cues->count() && by == 0xFFFFFFFF; ++k)
        {
            const ShowTree::CueList *l = st->listOfCue(cues->at(k));
            if (l != nullptr && l->id == place.id)
                by = cues->at(k);
        }
        if (by == 0xFFFFFFFF)
            return false;
    }
    Place now = songOfCue(by);
    if (now.scope != SectionPlace || now.id != place.id)
        return false;
    now.anchor = place.anchor;
    now.scheme = place.scheme;
    *out = now;
    return true;
}

QString ControlMap::heldReason(const Target &target) const
{
    const auto held = m_heldSongs.constFind(targetKey(target));
    if (held == m_heldSongs.constEnd())
        return QString();
    if (!held->hitPlace.isEmpty())
        return tr("its hit is %1 now, and this control already has another trigger there: it is kept, not "
                  "used. Choose a place in Works, or remove it.").arg(held->hitPlace);
    return tr("the song it worked in (%1) is gone, or moved where this control already has another trigger "
              "and so has its cue list: it is kept, not used. Choose a place in Works, or remove it.")
            .arg(held->name);
}

void ControlMap::rememberPlaces()
{
    ShowTreeController *st = m_doc->showTree();
    if (st == nullptr)
        return;
    for (Binding &b : m_bindings)
    {
        /* A song's anchor: its first cue now, under the scheme now -- the
           cue the next edit finds it by, as its name (rekeySections()) and
           its hits (followSongHits()) are. A held one keeps what it had. */
        if (b.place.scope == SectionPlace && ShowTree::songPlaces() && !m_heldSongs.contains(targetKey(b.target)))
        {
            const ShowTree::CueList *l = st->cueList(b.place.id);
            for (const ShowTree::Section &sec : st->sections(b.place.id))
                if (ShowTree::sectionId(sec) == b.place.song)
                {
                    b.place.anchor = sec.headCue;
                    b.place.scheme = int(st->listNumbering(b.place.id));
                    // Its cues: what its anchor is taken again from if the anchor goes.
                    QList<quint32> ids;
                    for (int k = sec.first; l != nullptr && k >= 0 && k <= sec.last && k < l->cues.count(); ++k)
                        ids << l->cues.at(k).id;
                    m_songCues.insert(targetKey(b.target), ids);
                }
        }
        if (b.place.scope == Everywhere || b.place.scope == NewerPlace || !placeExists(b.place))
            continue;
        PlaceHome home;
        home.name = placeName(b.place);
        quint32 list = 0xFFFFFFFF;
        switch (b.place.scope)
        {
            case ProductionPlace:
                home.production = b.place.id;
                break;
            case ListPlace:
                list = b.place.id;
                break;
            case CuePlace:
                list = listOfCueId(b.place.id);
                break;
            case SectionPlace:
                list = b.place.id;
                break;
            case Everywhere:
            case NewerPlace:
                break;
        }
        if (list != 0xFFFFFFFF)
            st->cueList(list, &home.production);
        m_placeHomes.insert(placeKey(b.place), home);
    }
}

void ControlMap::resolveSpotterPlaces()
{
    const OutputRuleKeeper *k = m_doc->outputRuleKeeper();
    const QList<OutputRuleKeeper::Spotter> people = k != nullptr ? k->spotterPeople()
                                                                : QList<OutputRuleKeeper::Spotter>();
    bool any = false;
    for (Binding &b : m_bindings)
    {
        if (b.target.type != SpotterStatusTarget || b.target.id == 0xFFFFFFFFu || !(b.target.id & kSpotterPlaceMark))
            continue;
        const int place = int(b.target.id & ~kSpotterPlaceMark);
        // Past the list: nobody's (gone), never the next person.
        b.target.id = place < people.size() ? people.at(place).id : 0xFFFFFFFFu;
        any = true;
    }
    if (any)
        changed(false);
}

void ControlMap::fixPlaces(bool fromEdit)
{
    if (m_bindings.isEmpty())
        return;
    ShowTreeController *st = m_doc->showTree();
    QHash<quint64, PlaceEntry> before;
    for (const Binding &b : std::as_const(m_bindings))
        before.insert(targetKey(b.target), placeEntry(b));
    bool moved = false;
    QList<QPair<quint32, quint32>> controls;
    auto usable = [this](const Binding &b, const Place &place) { return isPlaceUsable(b, place); };
    auto isHeld = [this](int j) { return m_heldSongs.contains(targetKey(m_bindings.at(j).target)); };
    auto hold = [&](int i, const QString &hitPlace = QString()) {
        Binding &b = m_bindings[i];
        if (isHeld(i))
        {
            // Held already: only why may have changed (said, not a change of place).
            m_heldSongs[targetKey(b.target)].hitPlace = hitPlace;
            return;
        }
        HeldSong h;
        h.name = m_placeHomes.value(placeKey(b.place)).name;
        if (h.name.isEmpty())
            h.name = tr("in song %1").arg(b.place.song);
        h.hitPlace = hitPlace;
        m_heldSongs.insert(targetKey(b.target), h);
        m_widened.remove(targetKey(b.target));
        moved = true;
        controls << qMakePair(b.universe, b.channel);
    };

    /* Every trigger's group: its control and the place it had when this
       fix-up began. A group (a pair stepping through, say) moves as one and
       never counts itself in its own way. */
    QList<QString> group;
    for (const Binding &b : std::as_const(m_bindings))
        /* (A held trigger is never in a live one's group, even with the same
           key: its key may name another song now.) */
        group << QStringLiteral("%1/%2/%3").arg(key(b.universe, b.channel)).arg(placeKey(b.place))
                     .arg(m_heldSongs.contains(targetKey(b.target)) ? QStringLiteral("held") : QString());
    // Where each one is, or is going this fix-up.
    QHash<int, Place> dest;
    /* A hit on RT and on a board control (Q440) works in one place: the board
       binding is moved or held as any trigger, the RT one follows it at the
       end -- never decided on its own. */
    auto followsBoard = [this](const Binding &b) {
        return isPad(b) && b.target.type == HitTarget && bindingIn(b.target, false) != nullptr;
    };
    auto boardIndexOf = [this](int j) {
        const Binding &b = m_bindings.at(j);
        for (int k = 0; k < m_bindings.count(); ++k)
            if (m_bindings.at(k).target == b.target && !isPad(m_bindings.at(k)))
                return k;
        return -1;
    };
    std::function<Place(int)> placeOf;
    placeOf = [&](int j) {
        // A follower is where its board binding is, or is going.
        if (followsBoard(m_bindings.at(j)))
        {
            const int k = boardIndexOf(j);
            if (k >= 0)
                return placeOf(k);
        }
        return dest.contains(j) ? dest.value(j) : m_bindings.at(j).place;
    };
    /* Whether @a place leaves the hit's RT control (the follower of board
       binding @a i) no room: another trigger there, or a GO in the way. */
    auto partnerBlocked = [&](int i, const Place &place) {
        const Binding &b = m_bindings.at(i);
        if (b.target.type != HitTarget || isPad(b))
            return false;
        for (int f = 0; f < m_bindings.count(); ++f)
        {
            const Binding &p = m_bindings.at(f);
            if (f == i || p.target != b.target || !isPad(p))
                continue;
            for (int j : m_byControl.value(key(p.universe, p.channel)))
            {
                const Binding &o = m_bindings.at(j);
                if (o.target == p.target)
                    continue;
                const Place at = placeOf(j);
                if (at == place || goShadows(o.target, at, b.target, place) || goShadows(b.target, place, o.target, at))
                    return true;
            }
        }
        return false;
    };
    /* Whether @a place is no place for binding @a i: another group on its
       control is there, or a GO-class trigger would be in the way (either
       way). A held trigger is in no one's way. */
    auto blocked = [&](int i, const Place &place) {
        const Binding &b = m_bindings.at(i);
        if (partnerBlocked(i, place))
            return true;
        QList<int> on = m_byControl.value(key(b.universe, b.channel));
        std::sort(on.begin(), on.end());
        for (int j : std::as_const(on))
        {
            if (j == i || group.at(j) == group.at(i) || isHeld(j))
                continue;
            const Binding &o = m_bindings.at(j);
            const Place at = placeOf(j);
            if (at == place || goShadows(o.target, at, b.target, place) || goShadows(b.target, place, o.target, at))
                return true;
        }
        return false;
    };
    auto groupOf = [&](int i) {
        QList<int> out;
        for (int j : m_byControl.value(key(m_bindings.at(i).universe, m_bindings.at(i).channel)))
            if (group.at(j) == group.at(i))
                out << j;
        std::sort(out.begin(), out.end());
        return out;
    };

    /* A song is what it is, not its number (Q422): each song place is
       found again by its anchor cue (resolveSong()), as its name and its
       hits are. Renumbered, its triggers go with it -- all as one set, in
       the table's order, so two songs swapped on one control swap theirs
       too. A song that is gone (its anchor deleted, no song under its
       scheme) holds its triggers; a held one is armed again when its
       anchor heads a song again with room for it. A hit's trigger whose
       song went follows its hit, as before. */
    QMap<int, Place> songMoves;
    QSet<int> reviving;
    for (int i = 0; st != nullptr && i < m_bindings.count(); ++i)
    {
        Binding &b = m_bindings[i];
        if (followsBoard(b))
            continue;
        if (b.place.scope != SectionPlace || !ShowTree::songPlaces())
            continue;               // songs off: nothing touches a song's trigger
        Place now;
        const QList<quint32> cues = m_songCues.value(targetKey(b.target));
        const bool found = resolveSong(b.place, &now, isHeld(i) ? nullptr : &cues);
        /* A hit's trigger whose hit is not in that song any more (moved to
           another song, a cue of another song, another list): it follows
           the hit, as at a cue or a list. Inside the hit's place (the hit
           moved to its production): it stays. */
        const bool hitLeft = found && b.target.type == HitTarget && targetExists(b.target)
                             && !isPlaceUsable(b, now);
        if (found && !hitLeft && (b.place.anchor == 0xFFFFFFFF || now.anchor == b.place.anchor)
            && now.song == b.place.song && !isHeld(i))
            continue;                   // where it is (an old file's: its anchor is taken below)
        if (found && !hitLeft)
        {
            if (isHeld(i))
                reviving.insert(i);
            if (isHeld(i) || now.song != b.place.song)
                songMoves.insert(i, now);
            continue;
        }
        /* A hit's trigger whose hit left (held or not): it follows the hit
           where that place is free, else it is held, saying so -- never
           brought back to a song its hit is not in. */
        if (b.target.type == HitTarget && targetExists(b.target))
        {
            const Place own = placeOfHit(b.target.id);
            if (!blocked(i, own))
            {
                Widened was;
                was.from = b.place;
                was.fromName = isHeld(i) ? m_heldSongs.value(targetKey(b.target)).name
                                         : m_placeHomes.value(placeKey(b.place)).name;
                was.to = own;
                m_heldSongs.remove(targetKey(b.target));
                m_widened.insert(targetKey(b.target), was);
                b.place = own;
                dest.insert(i, own);
                moved = true;
                controls << qMakePair(b.universe, b.channel);
                continue;
            }
            hold(i, placeName(own));
            continue;
        }
        if (isHeld(i))
            continue;
        hold(i);
    }
    /* Which moves are taken, in the table's order, a group as one: a move
       is in the way of a place a trigger keeps (one not moving, not held)
       or one taken before it -- never of one decided after it, so of two
       held triggers coming back to one place the first in the table has
       it and the next stays held. A group not taken goes to its list (or
       is held), so the place it leaves is free for the others. */
    const QList<int> candidates = songMoves.keys();      // in the table's order
    QSet<int> accepted, rejected;
    auto conflict = [&](int k, const Place &place) {
        const Binding &b = m_bindings.at(k);
        if (partnerBlocked(k, place))
            return true;
        QList<int> on = m_byControl.value(key(b.universe, b.channel));
        std::sort(on.begin(), on.end());
        for (int j : std::as_const(on))
        {
            if (j == k || group.at(j) == group.at(k))
                continue;
            if (songMoves.contains(j) && !accepted.contains(j))
                continue;                   // decided after, or not taken: leaves its place
            if (isHeld(j) && !accepted.contains(j))
                continue;                   // held: in no one's way
            const Binding &o = m_bindings.at(j);
            const Place at = accepted.contains(j) ? songMoves.value(j) : placeOf(j);
            if (at == place || goShadows(o.target, at, b.target, place) || goShadows(b.target, place, o.target, at))
                return true;
        }
        return false;
    };
    for (int i : candidates)
    {
        if (accepted.contains(i) || rejected.contains(i))
            continue;
        QList<int> members;
        for (int k : groupOf(i))
            if (songMoves.contains(k))
                members << k;
        bool ok = true;
        for (int k : std::as_const(members))
            ok = ok && !conflict(k, songMoves.value(k));
        for (int k : std::as_const(members))
        {
            if (ok)
            {
                accepted.insert(k);
                dest.insert(k, songMoves.value(k));
            }
            else
            {
                rejected.insert(k);
            }
        }
    }
    QSet<int> followed;
    for (int i : candidates)
    {
        if (!accepted.contains(i))
            continue;
        Binding &b = m_bindings[i];
        m_widened.remove(targetKey(b.target));
        if (m_heldSongs.remove(targetKey(b.target)) > 0 || b.place != songMoves.value(i))
        {
            moved = true;
            controls << qMakePair(b.universe, b.channel);
        }
        b.place = songMoves.value(i);
        followed.insert(i);
    }
    for (int i : candidates)
    {
        if (followed.contains(i))
            continue;
        // A held one with no room yet: held still.
        if (reviving.contains(i))
            continue;
        /* Its new key has another trigger: the whole group to its list --
           never wider -- when nothing there is in the way (another trigger,
           a GO it would shadow or be shadowed by); else held. */
        QList<int> members;
        for (int k : groupOf(i))
            if (songMoves.contains(k))
                members << k;
        const Place list = inList(m_bindings.at(i).place.id);
        bool listFree = st != nullptr && st->cueList(list.id) != nullptr;
        for (int k : std::as_const(members))
            listFree = listFree && !blocked(k, list);
        for (int k : std::as_const(members))
        {
            followed.insert(k);
            if (!listFree)
            {
                hold(k);
                continue;
            }
            Binding &b = m_bindings[k];
            Widened was;
            was.from = b.place;
            was.fromName = m_placeHomes.value(placeKey(b.place)).name;
            was.to = list;
            m_widened.insert(targetKey(b.target), was);
            b.place = list;
            dest.insert(k, list);
            moved = true;
            controls << qMakePair(b.universe, b.channel);
        }
    }

    for (int i = 0; i < m_bindings.count(); ++i)
    {
        if (followed.contains(i) || isHeld(i) || followsBoard(m_bindings.at(i)))
            continue;
        Binding &b = m_bindings[i];
        // Widened, and its place is back (a song: its anchor heads one again): back there.
        auto w = m_widened.find(targetKey(b.target));
        if (w != m_widened.end() && b.place == w->to)
        {
            Place back = w->from;
            // (A hit's trigger goes back only where its hit is.)
            const bool ok = w->from.scope == SectionPlace
                                ? resolveSong(w->from, &back) && w->from.anchor != 0xFFFFFFFF && usable(b, back)
                                : usable(b, w->from);
            if (ok && !blocked(i, back))
            {
                b.place = back;
                dest.insert(i, back);
                m_widened.erase(w);
                moved = true;
                controls << qMakePair(b.universe, b.channel);
                continue;
            }
        }
        // A song's (the song phase above has it), everywhere, a newer version's, or still there.
        if (b.place.scope == SectionPlace || b.place.scope == Everywhere || b.place.scope == NewerPlace
            || usable(b, b.place))
            continue;
        /* Its cue, list or production is gone: as a scoped hit's (Q154,
           ShowTreeController::normalizeLooks), it moves up to its
           production, else everywhere -- never left at a place that can
           never be live, where it would never fire again. A place in the
           way (another trigger there, a GO either way) is passed over while
           a wider one is free. */
        const PlaceHome home = m_placeHomes.value(placeKey(b.place));
        Place to;
        if (b.target.type == HitTarget && targetExists(b.target))
            to = placeOfHit(b.target.id);       // the hit's own place now
        else if (b.place.scope != ProductionPlace && home.production != 0xFFFFFFFF && st != nullptr
                 && st->production(home.production) != nullptr)
            to = inProduction(home.production);
        // (A hit stays at its own place: wider, it would hold the control where it cannot fire.)
        if (b.target.type != HitTarget && to.scope != Everywhere && blocked(i, to) && !blocked(i, Place()))
            to = Place();
        /* Every place it could go is in the way: it is held where it is (a
           place that is gone is never live, so it never fires) rather than
           step through with that one, which nobody chose and Learn and
           setPlace() refuse. placeNote() says so; the next fix-up widens it
           once one is free. */
        if (blocked(i, to))
            continue;
        Widened was;
        const auto had = m_widened.constFind(targetKey(b.target));
        if (had != m_widened.constEnd())
        {
            was.from = had->from;          // widened twice: where it was first
            was.fromName = had->fromName;
        }
        else
        {
            was.from = b.place;
            was.fromName = home.name;
        }
        was.to = to;
        m_widened.insert(targetKey(b.target), was);
        b.place = to;
        dest.insert(i, to);
        moved = true;
        controls << qMakePair(b.universe, b.channel);
    }
    // The RT bindings follow their board bindings (Q440).
    for (Binding &b : m_bindings)
    {
        if (!followsBoard(b))
            continue;
        const Binding *bb = bindingIn(b.target, false);
        // (RT keeps its own place when it has no room at the board's: a file's, said at load.)
        if (bb->place == b.place || !placeConflict(b, bb->place).isEmpty())
            continue;
        b.place = bb->place;
        moved = true;
        controls << qMakePair(b.universe, b.channel);
    }
    if (moved)
    {
        m_step.clear();
        changed(true);              // and rememberPlaces(): the anchors
    }
    else
    {
        rememberPlaces();
    }
    for (const QPair<quint32, quint32> &c : std::as_const(controls))
        sendControlLamp(c.first, c.second, true);
    /* A new tree step: its Undo puts the places back as they were before
       it (before the tree is back, so the fix-up that follows finds them
       right), its Redo as they are now. */
    QHash<quint64, PlaceChange> changes;
    for (const Binding &b : std::as_const(m_bindings))
    {
        const quint64 tk = targetKey(b.target);
        const PlaceEntry now = placeEntry(b);
        const auto was = before.constFind(tk);
        if (was == before.constEnd() || *was == now)
            continue;
        PlaceChange c;
        c.before = *was;
        c.after = now;
        changes.insert(tk, c);
    }
    if (fromEdit && st != nullptr && !changes.isEmpty())
    {
        QPointer<ControlMap> self(this);
        st->attachToLastStep([self, changes](bool undone) {
            if (undone && self != nullptr)
                self->restorePlaces(changes, true);
        });
        st->attachToLastStep([self, changes](bool undone) {
            if (!undone && self != nullptr)
                self->restorePlaces(changes, false);
        }, true);
    }
}

bool ControlMap::isPlaceUsable(const Binding &b, const Place &place) const
{
    /* It is in the show, and a hit's is not apart from where the hit lives
       now (a hit fires only inside its own place: moved to another list, a
       trigger left at a cue of the old one would be armed where the hit
       can never fire). */
    if (!placeExists(place))
        return false;
    if (b.target.type != HitTarget || !targetExists(b.target))
        return true;
    const Place own = placeOfHit(b.target.id);
    return isPlaceWithin(place, own) || isPlaceWithin(own, place);
}

QString ControlMap::placeNote(const Target &target) const
{
    const Binding *b = binding(target);
    if (b == nullptr)
        return QString();
    if (b->place.scope == NewerPlace)
        return tr("%1: its place (%2) is from a newer version of qlcconsole, so it never fires here. "
                  "It is kept and saved as it was; choose a place in Works to use it here.")
                .arg(targetName(target), b->place.newerScope);
    const QString held = heldReason(target);
    if (!held.isEmpty())
        return tr("%1: %2").arg(targetName(target), held);
    // Held by fixPlaces(): its place went, and every place it could go has
    // another trigger on its control.
    if (b->place.scope != Everywhere && !isPlaceUsable(*b, b->place))
    {
        QString from = m_placeHomes.value(placeKey(b->place)).name;
        if (from.isEmpty())
            from = placeName(b->place);
        if (placeExists(b->place))
            return tr("%1 worked only %2, where the hit is not any more, and the hit's place already has "
                      "another trigger on this control: it never fires now. Choose a place in Works, or "
                      "remove it.").arg(targetName(target), from);
        return tr("%1 worked only %2, which was deleted, and every place it could move to already has "
                  "another trigger on this control: it never fires now. Choose a place in Works, or "
                  "remove it.").arg(targetName(target), from);
    }
    const auto w = m_widened.constFind(targetKey(target));
    if (w == m_widened.constEnd() || w->to != b->place)
        return QString();
    const QString from = w->fromName.isEmpty()
            ? (w->from.scope == CuePlace ? tr("in a cue") : w->from.scope == SectionPlace ? tr("in a song")
               : w->from.scope == ListPlace ? tr("in a cue list") : tr("in a production"))
            : w->fromName;
    if (placeExists(w->from))
        return tr("%1 worked only %2, where the hit is not any more: it works %3 now, where the hit is.")
                .arg(targetName(target), from, placeName(b->place));
    return tr("%1 worked only %2, which was deleted: it works %3 now.")
            .arg(targetName(target), from, placeName(b->place));
}

QStringList ControlMap::placeNotes() const
{
    QStringList out;
    for (const Binding &b : m_bindings)
    {
        const QString note = placeNote(b.target);
        if (!note.isEmpty())
            out << note;
    }
    return out;
}

QList<ControlMap::Place> ControlMap::placeChoices(const Place &where) const
{
    return placeChoices(where, Target());
}

QList<ControlMap::Place> ControlMap::placeChoices(const Place &where, const Target &target) const
{
    // The stop and a console job (Q424): everywhere, always.
    if (target.type == EmergencyStopTarget || (isJobType(target.type) && !jobMayHavePlace(target.type)))
        return { Place() };
    ShowTreeController *st = m_doc->showTree();
    QList<Place> out;
    auto add = [&out](const Place &p) {
        if (!out.contains(p))
            out << p;
    };
    // A place and the ones around it: a cue, its list, its production.
    auto around = [&](const Place &p) {
        if (st == nullptr || p.scope == Everywhere || p.scope == NewerPlace)
            return;
        quint32 list = 0xFFFFFFFF, prod = 0xFFFFFFFF;
        if (p.scope == CuePlace)
        {
            quint32 parent = 0xFFFFFFFF;
            const ShowTree::CueList *l = st->listOfCue(st->isSubCue(p.id, &parent) ? parent : p.id);
            if (l == nullptr || l->looks)
                return;
            add(p);
            list = l->id;
            // Its song (Q422), between the cue and the list.
            const Place song = ShowTree::songPlaces() ? songOfCue(p.id) : Place();
            if (song.scope == SectionPlace)
                add(song);
        }
        else if (p.scope == SectionPlace)
        {
            if (!ShowTree::songPlaces() || !st->songExists(p.id, p.song))
                return;
            add(p);
            list = p.id;
        }
        else if (p.scope == ListPlace)
        {
            list = p.id;
        }
        else
        {
            prod = p.id;
        }
        if (list != 0xFFFFFFFF)
        {
            if (st->cueList(list, &prod) == nullptr)
                return;
            add(inList(list));
        }
        if (prod != 0xFFFFFFFF && st->production(prod) != nullptr)
            add(inProduction(prod));
    };
    around(where);
    add(Place());
    // Where you are now: the Run tab's live cue, else what the Show Tree has selected.
    Place now;
    const quint32 run = runList();
    const quint32 live = st == nullptr || run == 0xFFFFFFFF ? 0xFFFFFFFF : st->runningCue(run);
    if (live != 0xFFFFFFFF)
        now = inCue(live);
    for (const Target &t : lookedAt())
    {
        if (now.scope != Everywhere)
            break;
        if (t.type == CueTarget)
            now = inCue(t.id);
        else if (t.type == CueListTarget)
            now = inList(t.id);
    }
    if (now.scope == Everywhere && !m_selectedSongs.isEmpty() && ShowTree::songPlaces())
        now = m_selectedSongs.first();
    if (now.scope == Everywhere && run != 0xFFFFFFFF)
        now = inList(run);
    // Narrowest first, then everywhere last.
    out.removeAll(Place());
    around(now);
    add(Place());
    if (target.type == HitTarget)
    {
        /* A hit fires only where its own place is live: a wider place would
           arm it where it cannot fire, dark, holding the control from a
           wider trigger that would. Its place and the ones inside it. */
        const Place own = placeOfHit(target.id);
        QList<Place> within;
        for (const Place &p : std::as_const(out))
            if (isPlaceWithin(p, own))
                within << p;
        if (!within.contains(own))
            within << own;
        return within;
    }
    return out;
}

/*****************************************************************************
 * Computer keys
 *****************************************************************************/

bool ControlMap::handleKey(quint32 channel, bool pressed)
{
    if (channel == 0)
        return false;
    const quint64 k = key(KeyboardUniverse, channel);
    if (!pressed)
    {
        // A release lets go of what its press fired, whatever the mode or
        // the arming is now: nothing stays held.
        m_blockedHeld.remove(k);
        if (!m_down.contains(k))
            return false;
        handleInput(KeyboardUniverse, channel, 0);
        return true;
    }
    if (m_down.contains(k))
        return true;    // held: one press
    if (!m_byControl.contains(k))
        return false;
    if (const Binding *stop = stopOn(k))
    {
        Q_UNUSED(stop)
        // A show file put the stop on a key: it does nothing, and says so.
        say(k, tr("The emergency stop is bound to a computer key, which cannot be the stop: a key works "
                  "only in Operate. Learn it on a MIDI or OSC button."));
        return false;
    }
    // The narrowest armed place has the key (Q296); none: it goes on to
    // whatever has the keyboard, and the footer says where it works.
    const Binding *b = bindingOn(KeyboardUniverse, channel);
    const Binding *running = b == nullptr ? runningOn(k) : nullptr;
    if (b == nullptr && running == nullptr)
    {
        sayNotLive(k);
        return false;
    }
    /* The key rule holds wherever its place is: in Design a scene or effect
       key, or one whose target is not armed, does nothing even to let go of
       what runs (in Operate a running one may still be let go, as on a
       surface). The key goes on to whatever has the keyboard; the footer
       says why it fired nothing. */
    const Binding *acting = b != nullptr ? b : running;
    if (!keyMayFire(acting->target) && (b != nullptr || m_doc->mode() != Doc::Operate))
    {
        say(k, tr("Not fired: %1. %2").arg(targetName(acting->target), refusalFor(acting->target)));
        return false;
    }
    handleInput(KeyboardUniverse, channel, UCHAR_MAX);
    return true;
}

void ControlMap::releaseKeys()
{
    QList<quint32> held;
    for (quint64 k : std::as_const(m_down))
        if (quint32(k >> 32) == KeyboardUniverse)
            held << quint32(k & 0xFFFFFFFF);
    for (quint32 ch : held)
        handleInput(KeyboardUniverse, ch, 0);
}

bool ControlMap::keyMayFire(const Target &target) const
{
    // One rule with a surface's (Q277); a key is also typing, so a scene or an
    // effect stays Operate-only on it.
    if (target.type == FunctionTarget)
        return m_doc->mode() == Doc::Operate;
    return surfaceMayFire(target);
}

QString ControlMap::refusalFor(const Target &target) const
{
    if (target.type == FunctionTarget)
        return tr("A key fires a scene or an effect in Operate.");
    if (target.type == HitTarget && m_doc->mode() == Doc::Operate)
        return tr("Its place is not live.");
    if (m_doc->mode() == Doc::Operate)
        return tr("Not now.");
    return tr("In Design a control fires only what is armed: the Run tab's list, or selected in the Show Tree.");
}

quint32 ControlMap::runList() const
{
    ShowTreeController *st = m_doc->showTree();
    if (st == nullptr)
        return 0xFFFFFFFF;
    if (m_runTabList != 0xFFFFFFFF && st->cueList(m_runTabList) != nullptr)
        return m_runTabList;
    // The Run tab's own choice: the current production's main cue list.
    ShowControl *sc = m_doc->showControl();
    const Chaser *ch = sc == nullptr ? nullptr : sc->cueList(QString());
    quint32 lid = 0xFFFFFFFF;
    if (ch != nullptr)
        st->productionOfChaser(ch->id(), &lid);
    return lid;
}

void ControlMap::setRunTabList(quint32 listId)
{
    if (listId == m_runTabList)
        return;
    m_runTabList = listId;
    // The show's: the pad and the Run tab play it next time too.
    m_doc->setModified();
    emit runTabListChanged(listId);
    emit armingChanged();
}

void ControlMap::setSelectedTargets(const QList<Target> &targets)
{
    if (targets == m_selected)
        return;
    m_selected = targets;
    emit armingChanged();
}

void ControlMap::setSelectedSongs(const QList<Place> &songs)
{
    if (songs == m_selectedSongs)
        return;
    m_selectedSongs = songs;
    emit armingChanged();
}

QList<ControlMap::Target> ControlMap::lookedAt() const
{
    /* A cue clicked in the Run tab, or opened from a board, is on stage as
       the preview and the Show Tree tab's selection is still another, or
       none: the hits under what you see are the ones its keys fire. */
    const ShowTreeController *st = m_doc->showTree();
    if (st == nullptr || !st->isPreviewOnStage())
        return m_selected;
    const quint32 id = st->previewedCue();
    if (st->cue(id) == nullptr)
        return m_selected;
    const Target shown = st->isLook(id) ? hit(id) : cue(id);
    if (m_selected.contains(shown))
        return m_selected;
    QList<Target> out;
    for (const Target &t : m_selected)
        if (t.type != CueTarget && t.type != HitTarget)
            out << t;
    return out << shown;
}

void ControlMap::slotPreviewChanged()
{
    const ShowTreeController *st = m_doc->showTree();
    const quint32 shown = st != nullptr && st->isPreviewOnStage() ? st->previewedCue() : 0xFFFFFFFF;
    if (shown == m_shownCue)
        return;
    m_shownCue = shown;
    emit armingChanged();
}

bool ControlMap::isArmed(const Target &target) const
{
    ShowTreeController *st = m_doc->showTree();
    if (st == nullptr || target.type == FunctionTarget || !target.isValid())
        return false;
    if (lookedAt().contains(target))
        return true;
    const quint32 run = runList();
    auto listArmed = [&](quint32 listId) {
        return listId != 0xFFFFFFFF && (listId == run || lookedAt().contains(cueList(listId)));
    };
    auto listOf = [this](quint32 cueId) { return listOfCueId(cueId); };
    switch (target.type)
    {
        case CueListTarget:
            return target.id == run;
        case CueListBackTarget:
            // Armed as the list's GO is: the run list, or the list selected.
            return target.id == run || lookedAt().contains(cueList(target.id));
        case CueTarget:
            return listArmed(listOf(target.id));
        case HitTarget:
        {
            if (st->isHitArmed(target.id))
                return true;    // its place is live, as for a VC button
            quint32 place = 0xFFFFFFFF;
            QString song;
            switch (st->hitScope(target.id, &place, &song))
            {
                case ShowTree::HitScope::Global:
                    return run != 0xFFFFFFFF;
                case ShowTree::HitScope::Production:
                {
                    quint32 hitProd = 0xFFFFFFFF, runProd = 0xFFFFFFFF;
                    st->cueList(listOf(target.id), &hitProd);
                    if (run == 0xFFFFFFFF || st->cueList(run, &runProd) == nullptr)
                        return false;
                    return hitProd != 0xFFFFFFFF && hitProd == runProd;
                }
                case ShowTree::HitScope::List:
                    return listArmed(place);
                case ShowTree::HitScope::Cue:
                    return isCueSelected(place) || listArmed(listOf(place));
                case ShowTree::HitScope::Section:
                {
                    if (!ShowTree::songPlaces())
                        return false;       // songs come in a later build
                    // Its song selected (its row or a cue of it), or its list armed.
                    const Place sp = inSong(place, song);
                    if (m_selectedSongs.contains(sp))
                        return true;
                    for (const Target &t : lookedAt())
                        if (t.type == CueTarget && songOfCue(t.id) == sp)
                            return true;
                    return listArmed(place);
                }
            }
            return false;
        }
        case FunctionTarget:
        case EmergencyStopTarget:
            break;
        case SubGoTarget:
        case FadeStopTarget:
        case BlackoutTarget:
        case BlindTarget:
        case FlashGroupTarget:
        case NextSongTarget:
        case PreviousSongTarget:
        case EditLiveStoreTarget:
        case ClearSelectionTarget:
        case TapTarget:
        case GroupLevelTarget:
        case EffectSpeedTarget:
        case EffectSizeTarget:
        case CycleTimelineTarget:
        case SpotterStatusTarget:
        case RecordCueTarget:
        case UpdateCueTarget:
        case DesignOperateTarget:
        case FireHitTarget:
            // The console's own job: armed in either mode, as the desk is.
            return true;
    }
    return false;
}

bool ControlMap::surfaceMayFire(const Target &target) const
{
    ShowTreeController *st = m_doc->showTree();
    const bool operate = m_doc->mode() == Doc::Operate;
    switch (target.type)
    {
        case FunctionTarget:
        case EmergencyStopTarget:
            return true;
        case SubGoTarget:
        case FadeStopTarget:
        case BlackoutTarget:
        case BlindTarget:
        case FlashGroupTarget:
        case NextSongTarget:
        case PreviousSongTarget:
        case EditLiveStoreTarget:
        case ClearSelectionTarget:
        case TapTarget:
        case GroupLevelTarget:
        case EffectSpeedTarget:
        case EffectSizeTarget:
        case CycleTimelineTarget:
        case SpotterStatusTarget:
        case RecordCueTarget:
        case UpdateCueTarget:
        case DesignOperateTarget:
        case FireHitTarget:
            /* The console's own job, as the toolbar's buttons: in either
               mode (a guarded one still takes Shift: pressJob()). */
            return true;
        case CueListTarget:
        case CueTarget:
        case CueListBackTarget:
            return operate || isArmed(target);
        case HitTarget:
            // Its place is live: the narrowest-place rule a VC button and
            // the phone page follow. In Design, armed as a key is.
            return operate ? st != nullptr && st->isHitArmed(target.id) : isArmed(target);
    }
    return false;
}

/*****************************************************************************
 * Feedback
 *****************************************************************************/

quint32 ControlMap::feedbackFunction(const Binding &b) const
{
    ShowTreeController *st = m_doc->showTree();
    switch (b.target.type)
    {
        case FunctionTarget:
            return b.target.id;
        case CueListTarget:
        case CueListBackTarget:
        {
            const ShowTree::CueList *l = st->cueList(b.target.id);
            return l == nullptr ? 0xFFFFFFFF : l->chaser;
        }
        case CueTarget:
        case HitTarget:
        {
            const ShowTree::Cue *c = st->cue(b.target.id);
            return c == nullptr ? 0xFFFFFFFF : c->collection;
        }
        case EmergencyStopTarget:
        case SubGoTarget:
        case FadeStopTarget:
        case BlackoutTarget:
        case BlindTarget:
        case FlashGroupTarget:
        case NextSongTarget:
        case PreviousSongTarget:
        case EditLiveStoreTarget:
        case ClearSelectionTarget:
        case TapTarget:
        case GroupLevelTarget:
        case EffectSpeedTarget:
        case EffectSizeTarget:
        case CycleTimelineTarget:
        case SpotterStatusTarget:
        case RecordCueTarget:
        case UpdateCueTarget:
        case DesignOperateTarget:
        case FireHitTarget:
            return 0xFFFFFFFF;
    }
    return 0xFFFFFFFF;
}

ControlMap::Lamp ControlMap::lamp(const Binding &b) const
{
    OutputRuleKeeper *rules = m_doc->outputRuleKeeper();
    const bool stopped = rules != nullptr && rules->emergencyStopped();
    /* The emergency stop has a light of its own: lit while the show is
       stopped, and ready at every other moment -- in either mode, whatever
       else is bound, however dark the stage is. It is never dark because
       something is not armed: it always works, so it always says so. */
    if (b.target.type == EmergencyStopTarget)
        return stopped ? LampStopped : LampStandby;
    if (!targetExists(b.target))
        return LampOff;         // the thing it fired is gone
    if (!boardKeyReason(b).isEmpty())
        return LampOff;         // on the board's Shift or a stop-chord key: it never fires
    // A board job's light is its own state's (Q355), read from where it lives.
    // A Flash at a place (Q424) is dark where it is not armed, unless held.
    if (isJobType(b.target.type))
        return jobMayHavePlace(b.target.type) && !b.desk && !isFlashing(b.target.id) && !isArmedOnControl(b)
                   ? LampOff : jobLamp(b);
    const quint32 fid = feedbackFunction(b);
    Function *f = fid == 0xFFFFFFFF ? nullptr : m_doc->function(fid);
    if (f != nullptr && f->isRunning())
        return LampRunning;
    if (b.mode == StopOnly)
        return LampOff;         // a press of it does nothing while nothing runs
    if (b.target.type == CueListBackTarget)
        return LampOff;         // Back on a list that is not running: no cue before
    if (stopped)
        return LampOff;         // after ALL OFF, dark until the next GO
    /* The desk's GO and Back are always armed: they play the Run tab's
       list in either mode (DeskRecord::goPressed()). */
    if (!b.desk)
    {
        // Its place is not live, or a narrower one has the control (Q296): a
        // press would not fire it.
        if (!isArmedOnControl(b))
            return LampOff;
        // The press rule itself (board Q269): a press that would be refused is
        // dark, so the desk says "not now" before anyone presses it.
        if (!surfaceMayFire(b.target))
            return LampOff;
    }
    if (b.target.type == CueListTarget)
    {
        /* A plain GO on the list: only while there is something left to
           play (the end of a single-shot list has nothing). A cue binding
           jumps to its cue, which works at any time, so it is not asked. */
        ShowControl *sc = m_doc->showControl();
        Chaser *chaser = targetChaser(b);
        if (sc == nullptr || chaser == nullptr || sc->standbyStep(chaser) < 0)
            return LampOff;
    }
    return LampStandby;
}

QString ControlMap::lampName(Lamp lamp)
{
    switch (lamp)
    {
        case LampOff:       return tr("Dark");
        case LampStandby:   return tr("Ready");
        case LampRunning:   return tr("Running");
        case LampHeld:      return tr("GO held");
        case LampStopped:   return tr("Stopped");
        case LampWaiting:   return tr("Waiting");
    }
    return QString();
}

uchar ControlMap::lampValue(Lamp lamp, bool dim)
{
    switch (lamp)
    {
        case LampOff:
            return 0;
        case LampStandby:
            /* Dim: 30 is MIDI velocity 15, the level the PMJ's own idle
               template lights its board at. A pad whose LEDs take a colour
               in the velocity shows nothing at a dim level, so with the
               dim light off a ready control stays dark (as before CS3). */
            return dim ? 30 : 0;
        case LampRunning:
        case LampHeld:
        case LampStopped:
        case LampWaiting:
            return UCHAR_MAX;
    }
    return 0;
}

bool ControlMap::idlesDim(const QString &profileName)
{
    return profileName.compare(QStringLiteral("PMJ Black 1"), Qt::CaseInsensitive) == 0;
}

bool ControlMap::profileLampRange(quint32 universe, quint32 channel, uchar *dim, uchar *lit) const
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    InputPatch *ip = iom == nullptr || isComputerControl(universe) ? nullptr : iom->inputPatch(universe);
    QLCInputProfile *profile = ip == nullptr ? nullptr : ip->profile();
    if (profile == nullptr || !idlesDim(profile->name()))
        return false;
    QLCInputChannel *ich = profile->channel(channel);
    if (ich == nullptr || ich->lowerValue() == 0)
        return false;
    // A MIDI profile's levels are velocities (0..127): the plugin halves
    // what it is sent (DMX2MIDI), so they go out doubled, 127 as 255.
    auto wire = [profile](uchar v) -> uchar {
        if (profile->type() != QLCInputProfile::MIDI)
            return v;
        return v >= 127 ? UCHAR_MAX : uchar(v * 2);
    };
    const uchar lo = wire(ich->lowerValue());
    const uchar hi = wire(ich->upperValue());
    if (hi <= lo)
        return false;   // no lit level above the dim one: not a range to light by
    if (dim != nullptr)
        *dim = lo;
    if (lit != nullptr)
        *lit = hi;
    return true;
}

uchar ControlMap::lampValueOn(const Binding &owner, Lamp lamp) const
{
    uchar dim = 0, lit = 0;
    if (!profileLampRange(owner.universe, owner.channel, &dim, &lit))
    {
        /* The emergency stop is never dimmed away (review finding 3): the
           switch is there for a pad whose lights are colours, and a panic
           button that cannot be found is worse than an odd colour. Its ready
           light is sent whatever the switch says. */
        const bool glow = m_dimWhenReady || owner.target.type == EmergencyStopTarget;
        return lampValue(lamp, glow);
    }
    /* The profile's own levels (the PMJ Black 1: 15 dim, 127 lit). Its
       board idles at the dim level, so "ready" at that level could not be
       told from a key that does nothing: a control lit at the profile's
       level is one a press would fire, now (a hit only while its place is
       live), or one whose thing runs; dim is everything else. The stop
       always works, so it is always lit (findable on a dark stage); after
       an ALL OFF it blinks lit / dim (stopBlinkStep()) until the next GO. */
    if (owner.target.type == EmergencyStopTarget)
        return lamp == LampStopped && !m_stopBlinkLit ? dim : lit;
    // A board that blinks by value blinks a running hit (board Q327).
    if (lamp == LampRunning && (owner.target.type == HitTarget || owner.target.type == FunctionTarget))
    {
        auto it = m_runningLamp.constFind(owner.universe);
        if (it != m_runningLamp.constEnd())
            return it.value();
    }
    return lamp == LampOff ? dim : lit;
}

void ControlMap::setRunningLampValue(quint32 universe, int value)
{
    const bool had = m_runningLamp.contains(universe);
    if (value < 0)
        m_runningLamp.remove(universe);
    else
        m_runningLamp.insert(universe, uchar(qMin(255, value)));
    if (had || value >= 0)
        sendLamps(false);
}

bool ControlMap::isBlinking(const Binding &b) const
{
    if (m_blinkLeft <= 0)
        return false;
    for (const Binding &e : m_blinking)
        if (e.universe == b.universe && e.channel == b.channel)
            return true;
    return false;
}

void ControlMap::setDimWhenReady(bool on)
{
    if (m_dimWhenReady == on)
        return;
    m_dimWhenReady = on;
    sendLamps(true);
    m_doc->setModified();
    emit lampsChanged();
}

void ControlMap::setShiftGuardStop(const QString &board, int setting)
{
    if (board.isEmpty() || shiftGuardStopSetting(board) == setting)
        return;
    if (setting == GuardAuto)
        m_shiftStopBoards.remove(board);
    else
        m_shiftStopBoards.insert(board, setting);
    m_doc->setModified();
    emit shiftGuardsChanged();
}

void ControlMap::setShiftGuardRelease(int setting)
{
    if (m_shiftRelease == setting)
        return;
    m_shiftRelease = setting;
    m_doc->setModified();
    emit shiftGuardsChanged();
}

void ControlMap::sendLampValue(const Binding &b, uchar value, bool force, int behaviour)
{
    InputOutputMap *iom = m_doc->inputOutputMap();
    if (iom == nullptr || isKey(b) || isPad(b))
        return;     // a computer key has no light, nor has the pad's RT here
    const quint64 k = key(b.universe, b.channel);
    // The value, and the pad's own pattern channel with it: a pulse is not the same lamp as steady.
    const int sent = int(value) | ((behaviour + 1) << 8);
    if (!force && m_lampSent.value(k, -1) == sent)
        return;     // nothing changed here: a mode switch sends nothing
    m_lampSent.insert(k, sent);
    /* A trigger learned on another board (the PMJ's MIDI channel 9 note 1)
       sits on a universe whose board is a drawn surface that has no such
       control: its light would be a note the board answers with some other
       lamp (an APC pad blinking at 8,2). The board has no lamp there. */
    {
        InputPatch *own = iom->inputPatch(b.universe);
        if (own != nullptr && own->profile() != nullptr)
        {
            const SurfaceLayout layout = SurfaceLayout::forProfile(own->profile()->name());
            if (layout.isValid() && layout.indexOf(b.channel) < 0
                && own->profile()->channel(b.channel) == nullptr)
                return;
        }
    }
    // The profile's own parameters for the control (a MIDI note's channel
    // and message), as a VC button's feedback takes them.
    QVariant params;
    InputPatch *ip = iom->inputPatch(b.universe);
    if (ip != nullptr && ip->profile() != nullptr)
    {
        QLCInputChannel *ich = ip->profile()->channel(b.channel);
        if (ich != nullptr)
            params = ip->profile()->channelExtraParams(ich);
    }
    if (behaviour >= 0)
        params = QVariant(behaviour);
    iom->sendFeedBack(b.universe, b.channel, value, params);
}

void ControlMap::sendLamp(const Binding &b, bool force)
{
    // One light per control: what the control does now (Q296).
    sendControlLamp(b.universe, b.channel, force);
}

void ControlMap::sendControlLamp(quint32 universe, quint32 channel, bool force)
{
    // The pad's RT has no light here (the pad's light bar is PadRun's).
    if (universe == PadUniverse)
        return;
    // A surface page's key in Design is the page's light (SurfacePages::sendLamps()).
    if (universe != KeyboardUniverse && m_doc->inputOutputMap() != nullptr
        && m_doc->inputOutputMap()->isPageControl(universe, channel))
        return;
    // A mixer board's strip or transport key in its mode: BoardTransport lights it.
    if (universe != KeyboardUniverse && m_transport != nullptr && m_transport->owns(universe, channel))
        return;
    Binding at;
    at.universe = universe;
    at.channel = channel;
    const quint64 k = key(universe, channel);
    if (!m_byControl.contains(k) && deskLampOn(k) == nullptr)
    {
        darkenLamp(at);     // nothing is bound there any more
        return;
    }
    const Binding *owner = lampOwner(k);
    // A fader's job is no light: a motor fader is moved to it, a plain one sent nothing.
    if (owner != nullptr && isFaderJob(owner->target.type))
    {
        sendFaderToMotor(*owner, force);
        return;
    }
    // A motor fader is never sent a lamp: a dark one would drive it to the bottom.
    if (isMotorFader(universe, channel))
        return;
    if (owner == nullptr)
    {
        // Nothing here would fire now (a hit whose place is not live): dark,
        // or the dim level of a profile that has one (profileLampRange()).
        uchar dim = 0;
        sendLampValue(at, profileLampRange(universe, channel, &dim, nullptr) ? dim : 0, force);
        return;
    }
    if (owner->target.type == SpotterStatusTarget)
    {
        sendStatusLamp(*owner, force);
        return;
    }
    const Lamp now = lamp(*owner);
    if (owner->target.type == EmergencyStopTarget && now == LampStopped
        && profileLampRange(universe, channel, nullptr, nullptr))
    {
        // The stopped state is a blink there: lit is its everyday light.
        if (m_stopBlink == nullptr)
        {
            m_stopBlink = new QTimer(this);
            connect(m_stopBlink, &QTimer::timeout, this, &ControlMap::stopBlinkStep);
        }
        if (!m_stopBlink->isActive())
        {
            m_stopBlinkLit = true;
            m_stopBlink->start(m_blinkMs);
        }
    }
    // The board's own levels where its layout gives them (SurfaceLamps: dim, on, the board's blink).
    SurfaceLamps::Wire w;
    if (layoutWire(*owner, lampState(*owner, now), &w))
        sendLampValue(at, w.value, force, w.midiChannel);
    else
        sendLampValue(at, lampValueOn(*owner, now), force);
}

SurfaceLamps::State ControlMap::lampState(const Binding &owner, Lamp lamp) const
{
    switch (lamp)
    {
        case LampOff:
            return SurfaceLamps::Dark;
        case LampStandby:
            // The Dim switch off: a ready control stays dark (never the stop: it is always findable).
            return m_dimWhenReady || owner.target.type == EmergencyStopTarget ? SurfaceLamps::Live
                                                                              : SurfaceLamps::Dark;
        case LampRunning:
        case LampHeld:
        case LampStopped:
        case LampWaiting:       // the board's blink where it has one
            break;
    }
    return SurfaceLamps::Engaged;
}

bool ControlMap::layoutWire(const Binding &owner, SurfaceLamps::State state, SurfaceLamps::Wire *w) const
{
    // A desk that idles dim has its profile's two levels (the PMJ: profileLampRange()).
    if (isComputerControl(owner.universe) || profileLampRange(owner.universe, owner.channel, nullptr, nullptr))
        return false;
    InputOutputMap *iom = m_doc->inputOutputMap();
    InputPatch *ip = iom != nullptr ? iom->inputPatch(owner.universe) : nullptr;
    const SurfaceLayout layout = SurfaceLayout::forProfile(ip != nullptr ? ip->profileName() : QString());
    if (!layout.isValid() || !layout.lampLevels(owner.channel).given)
        return false;
    SurfaceLamps::Hue hue = SurfaceLamps::Neutral;
    switch (owner.target.type)
    {
        case EmergencyStopTarget: hue = SurfaceLamps::Stop; break;
        case CueListTarget:       hue = SurfaceLamps::Go; break;
        case CueListBackTarget:   hue = SurfaceLamps::Back; break;
        default:                  break;
    }
    if (w != nullptr)
        *w = SurfaceLamps::wire(layout, owner.channel, state, hue);
    return true;
}

void ControlMap::sendLamps(bool force, quint32 onlyUniverse)
{
    refreshDeskTargets();
    QSet<quint64> done;
    // The desk's first: its controls are its own (Q309), whatever is bound there.
    const QList<Binding> all = m_deskLamps + m_bindings;
    for (const Binding &b : all)
    {
        if (onlyUniverse != UINT_MAX && b.universe != onlyUniverse)
            continue;       // another board's lights are not this one's to send
        const quint64 k = key(b.universe, b.channel);
        if (done.contains(k))
            continue;       // one light per control
        done.insert(k);
        if (isBlinking(b))
            continue;       // the blink has it until it is done
        sendControlLamp(b.universe, b.channel, force);
    }
}

void ControlMap::refreshDeskTargets()
{
    // The desk's GO and Back play the Run tab's list, whichever it is now.
    const quint32 list = m_deskLamps.isEmpty() ? 0xFFFFFFFF : runList();
    for (Binding &b : m_deskLamps)
        if (b.target.type == CueListTarget || b.target.type == CueListBackTarget)
            b.target.id = list;
}

const ControlMap::Binding *ControlMap::deskLampOn(quint64 k) const
{
    for (const Binding &b : m_deskLamps)
        if (key(b.universe, b.channel) == k)
            return &b;
    return nullptr;
}

const ControlMap::Binding *ControlMap::lampOwner(quint64 k) const
{
    // This computer's desk has its controls (Q309): a show trigger there is blocked.
    if (const Binding *desk = deskLampOn(k))
        return desk;
    if (const Binding *stop = stopOn(k))
        return stop;
    Binding next;
    if (pick(k, &next, false))
        return bindingIn(next.target, quint32(k >> 32) == PadUniverse);
    return runningOn(k);
}

ControlMap::Lamp ControlMap::controlLamp(quint32 universe, quint32 channel) const
{
    const Binding *owner = lampOwner(key(universe, channel));
    return owner == nullptr ? LampOff : lamp(*owner);
}

void ControlMap::darkenLamp(const Binding &b)
{
    // A control that fires nothing stops blinking too, rather than go on
    // for the rest of the hold's blink on a trigger that has gone.
    for (int i = m_blinking.count() - 1; i >= 0; --i)
        if (m_blinking.at(i).universe == b.universe && m_blinking.at(i).channel == b.channel)
            m_blinking.removeAt(i);
    if (m_blinking.isEmpty())
        m_blinkLeft = 0;    // the chain in flight ends at its next step
    // A motor fader given no job stays where it is (a 0 would pull it down).
    if (!isMotorFader(b.universe, b.channel))
        sendLampValue(b, 0, true);
    m_lampSent.remove(key(b.universe, b.channel));
}

void ControlMap::resendFeedback()
{
    sendLamps(true);
    if (m_transport != nullptr)
        m_transport->resendAll();
}

void ControlMap::dropTouches(quint32 universe)
{
    for (const quint64 fk : m_faderTouched.values())
        if (quint32(fk >> 32) == universe)
        {
            m_faderTouched.remove(fk);
            m_touchSeen.remove(fk);
        }
}

void ControlMap::slotLampsMayHaveChanged()
{
    /* One pass per turn of the event loop, never one per event (review
       finding 1). A collection starting thirty scenes sends thirty
       functionStarted; each pass asks ShowControl::standbyStep() for every
       cue-list binding, and that takes the Chaser mutexes the ChaserRunner
       holds while it steps on the MasterTimer thread. Thirty passes would
       contend with the DMX tick for no gain: the lights are the same
       either way, so they are worked out once, after the batch. */
    if (!hasLamps() || m_lampsQueued)
        return;
    m_lampsQueued = true;
    QTimer::singleShot(0, this, [this]() {
        m_lampsQueued = false;
        if (!hasLamps())
            return;
        sendLamps(false);
        emit lampsChanged();
    });
}

void ControlMap::slotGuardHeld(const QString &text, quint32 chaserId)
{
    Q_UNUSED(text)
    /* The guard held a GO (or a Back, a Stop...) on this list: every
       control that GOes it blinks twice, so the surface says what the Run
       tab, the footer and the pad say (rule 2 of the double-GO guard). */
    refreshDeskTargets();
    QList<Binding> blinking;
    const QList<Binding> all = m_deskLamps + m_bindings;
    for (const Binding &b : all)
    {
        const Chaser *chaser = targetChaser(b);
        // Only where the control is this binding's now (Q296).
        const Binding *owner = lampOwner(key(b.universe, b.channel));
        if (chaser != nullptr && chaser->id() == chaserId && !isKey(b) && !isPad(b)
            && owner != nullptr && owner->target == b.target && owner->desk == b.desk)
            blinking.append(b);
    }
    if (blinking.isEmpty())
        return;
    // A hold on another list while one blinks: the first one's lights go
    // back to the truth rather than stay wherever its last step left them.
    const QList<Binding> was = m_blinking;
    m_blinking = blinking;
    for (const Binding &b : was)
        if (!isBlinking(b))
            sendLamp(b, true);
    /* One chain, however many holds arrive (review finding 4). The
       counter alone could not say whether a chain was in flight: it is 0
       for the whole of the last step's wait, so a hold landing there used
       to start a second chain, and the two shared the counter -- twice the
       rate, or one blink. */
    m_blinkLeft = 4;        // on, off, on, off: two blinks
    emit lampsChanged();    // the table says "GO held" while it blinks
    if (!m_blinkRunning)
    {
        m_blinkRunning = true;
        blinkStep();
    }
}

void ControlMap::blinkStep()
{
    if (m_blinkLeft <= 0)
    {
        // Done: back to what each light says now.
        m_blinkRunning = false;
        const QList<Binding> was = m_blinking;
        m_blinking.clear();
        for (const Binding &b : was)
            sendLamp(b, true);
        emit lampsChanged();
        return;
    }
    const bool on = (m_blinkLeft % 2) == 0;
    for (const Binding &b : std::as_const(m_blinking))
    {
        // Off is the profile's dim level on a desk that idles there.
        uchar dim = 0;
        const uchar off = profileLampRange(b.universe, b.channel, &dim, nullptr) ? dim : 0;
        SurfaceLamps::Wire w;
        if (on && layoutWire(b, SurfaceLamps::On, &w))
            sendLampValue(b, w.value, true, w.midiChannel);     // the board's steady full, never its own blink
        else
            sendLampValue(b, on ? lampValueOn(b, LampHeld) : off, true);
    }
    --m_blinkLeft;
    QTimer::singleShot(m_blinkMs, this, &ControlMap::blinkStep);
}

void ControlMap::stopBlinkStep()
{
    OutputRuleKeeper *rules = m_doc->outputRuleKeeper();
    const bool stopped = rules != nullptr && rules->emergencyStopped();
    m_stopBlinkLit = stopped ? !m_stopBlinkLit : true;
    bool any = false;
    const QList<Binding> all = m_deskLamps + m_bindings;
    for (const Binding &b : all)
    {
        if (b.target.type != EmergencyStopTarget || !profileLampRange(b.universe, b.channel, nullptr, nullptr))
            continue;
        if (!b.desk && deskLampOn(key(b.universe, b.channel)) != nullptr)
            continue;   // the desk has that control
        any = true;
        sendLampValue(b, lampValueOn(b, stopped ? LampStopped : lamp(b)), true);
    }
    if (!stopped || !any)
    {
        m_stopBlinkLit = true;
        m_stopBlink->stop();
    }
}

void ControlMap::slotFunctionStarted(quint32 id)
{
    Q_UNUSED(id)
    slotLampsMayHaveChanged();
}

void ControlMap::slotFunctionStopped(quint32 id)
{
    m_heldStarted.remove(id);
    slotLampsMayHaveChanged();
}

void ControlMap::slotFunctionRemoved(quint32 id)
{
    // Only a function binding goes: a cue's collection is rebaked under it.
    if (binding(function(id)) != nullptr)
        removeBinding(function(id));
}

void ControlMap::slotInputDeviceConnected()
{
    resendFeedback();
}

void ControlMap::slotDeskChanged()
{
    const DeskRecord *desk = m_doc->deskRecord();
    QList<Binding> lamps;
    if (desk != nullptr)
    {
        const quint32 list = runList();
        for (DeskRecord::Role role : { DeskRecord::Stop, DeskRecord::Go, DeskRecord::Back })
        {
            if (!desk->isLive(role))
                continue;   // not set, off here, or not reachable: no light of ours
            Target t = emergencyStop();
            if (role == DeskRecord::Go)
                t = cueList(list);
            else if (role == DeskRecord::Back)
                t = cueListBack(list);
            Binding b(desk->universeOf(role), desk->binding(role).channel, t);
            b.desk = true;
            lamps << b;
        }
        // This computer's console jobs, live (Q431): the map fires and lights them.
        const QHash<quint64, QString> jobs = desk->liveJobs();
        QList<quint64> keys = jobs.keys();
        std::sort(keys.begin(), keys.end());
        for (const quint64 k : std::as_const(keys))
        {
            Target t;
            if (!consoleJobFromKey(jobs.value(k), &t))
                continue;
            Binding b(quint32(k >> 32), quint32(k & 0xFFFFFFFF), t, modesFor(t.type).first());
            b.desk = true;
            lamps << b;
        }
    }
    /* A control the desk let go of: dark, unless the show binds it (its
       light is the show's again). */
    const QList<Binding> was = m_deskLamps;
    m_deskLamps = lamps;
    // The counts of what is heard (Shift, a fader's touch) and the arming follow.
    rebuild();
    // The pages leave a key this computer's console job has (Surfaces S3).
    m_surfacePages->deskChanged();
    for (const Binding &b : was)
    {
        const quint64 k = key(b.universe, b.channel);
        if (deskLampOn(k) == nullptr)
            sendControlLamp(b.universe, b.channel, true);
    }
    updateConnections();
    for (const Binding &b : std::as_const(m_deskLamps))
        sendControlLamp(b.universe, b.channel, true);
    // Q314: the show's GO of the Run tab's list is armed again, or not.
    emit armingChanged();
}

/*****************************************************************************
 * Load & Save
 *****************************************************************************/

bool ControlMap::saveXML(QXmlStreamWriter *doc) const
{
    if (doc == nullptr)
        return false;
    if (m_bindings.isEmpty() && m_kept.isEmpty() && m_encoderBank->device().encoders < 0 && m_runTabList == 0xFFFFFFFF
        && m_dimWhenReady && !m_surfacePages->hasShowSets()
        && m_shiftStopBoards.isEmpty() && m_shiftRelease == GuardAuto && m_placed.isEmpty() && m_boardBank.isEmpty())
        return true;    // a show with none saves as before
    doc->writeStartElement(KXMLQLCControlMap);
    // The list the Run tab (and so the pad) plays, when it is not the main one.
    if (m_runTabList != 0xFFFFFFFF)
        doc->writeAttribute(KXMLRunList, QString::number(m_runTabList));
    // Only when the dim light is off: a show with it on saves as before.
    if (!m_dimWhenReady)
        doc->writeAttribute(KXMLLights, QStringLiteral("onoff"));
    // Only when the show overrides the board's own default.
    if (m_shiftRelease != GuardAuto)
        doc->writeAttribute(KXMLShiftRelease, m_shiftRelease == GuardOn ? QStringLiteral("on") : QStringLiteral("off"));
    // Each board's own "Stop needs Shift" (board Q392), in a steady order.
    QStringList guarded = m_shiftStopBoards.keys();
    guarded.sort();
    for (const QString &board : std::as_const(guarded))
    {
        doc->writeStartElement(KXMLStopGuard);
        doc->writeAttribute(KXMLStopGuardBoard, board);
        doc->writeAttribute(KXMLStopGuardShift, m_shiftStopBoards.value(board) == GuardOn ? QStringLiteral("on")
                                                                                         : QStringLiteral("off"));
        doc->writeEndElement();
    }
    for (const Binding &b : m_bindings)
    {
        doc->writeStartElement(KXMLTrigger);
        if (isKey(b))
        {
            // Key in place of Universe/Channel: a build without keys skips it.
            doc->writeAttribute(KXMLKey, QKeySequence(QKeyCombination::fromCombined(int(b.channel)))
                                             .toString(QKeySequence::PortableText));
        }
        else if (isPad(b))
        {
            /* The pad's RT (Q439), in place of Universe/Channel: a build
               before it keeps the trigger as it came and never fires it. */
            doc->writeAttribute(KXMLPad, KXMLPadRt);
        }
        else
        {
            doc->writeAttribute(KXMLUniverse, QString::number(b.universe));
            doc->writeAttribute(KXMLChannel, QString::number(b.channel));
        }
        doc->writeAttribute(KXMLTarget, typeToString(b.target.type));
        if (b.target.type == SpotterStatusTarget)
        {
            /* The spotter's stable id in SpotterId; ID keeps the list place
               the first H4 builds (0.5.3 dev, build 5772) read it as, so they
               still show the right person (one gone: past the list, dark). */
            const int place = spotterIndex(b.target.id);
            doc->writeAttribute(KXMLID, QString::number(place >= 0 ? quint32(place) : 0xFFFFFFFFu));
            doc->writeAttribute(KXMLSpotterId, QString::number(b.target.id));
        }
        else
        {
            doc->writeAttribute(KXMLID, QString::number(b.target.id));
        }
        if (b.mode != Toggle)
            doc->writeAttribute(KXMLMode, modeToString(b.mode));
        // Its place, as a hit's (Scope=, ScopeOf=); everywhere says nothing,
        // so an older build loads it as it always was.
        if (b.place.scope == NewerPlace)
        {
            // A newer version's place: back as it came, for that version.
            doc->writeAttribute(KXMLScope, b.place.newerScope);
            if (!b.place.newerOf.isNull())
                doc->writeAttribute(KXMLScopeOf, b.place.newerOf);
            if (!b.place.song.isNull())
                doc->writeAttribute(KXMLScopeKey, b.place.song);
        }
        else if (b.place.scope != Everywhere)
        {
            doc->writeAttribute(KXMLScope, placeScopeToString(b.place.scope));
            doc->writeAttribute(KXMLScopeOf, QString::number(b.place.id));
            /* A song (Q422): its key, its anchor cue and scheme (what the
               song is), and whether it is held. A build before songs keeps
               it disarmed (NewerPlace). */
            if (b.place.scope == SectionPlace)
            {
                doc->writeAttribute(KXMLScopeKey, b.place.song);
                if (b.place.anchor != 0xFFFFFFFF)
                    doc->writeAttribute(KXMLScopeAnchor, QString::number(b.place.anchor));
                if (b.place.scheme >= 0)
                    doc->writeAttribute(KXMLScopeScheme,
                                        ShowTree::numberingToString(ShowTree::Numbering(b.place.scheme)));
                if (m_heldSongs.contains(targetKey(b.target)))
                    doc->writeAttribute(KXMLScopeHeld, QStringLiteral("1"));
            }
        }
        // What a newer build added to the stop: back as it came.
        if (b.target.type == EmergencyStopTarget)
            for (const QPair<QString, QString> &a : m_stopExtra)
                doc->writeAttribute(a.first, a.second);
        doc->writeEndElement();
    }
    // Triggers whose target this build does not know: back as they came (A6).
    for (const KeptTrigger &kt : m_kept)
    {
        doc->writeStartElement(KXMLTrigger);
        for (const QPair<QString, QString> &a : kt.attributes)
            doc->writeAttribute(a.first, a.second);
        doc->writeEndElement();
    }
    // What a board's set-up and paging placed, and its bank (an older build skips them).
    for (auto it = m_placed.constBegin(); it != m_placed.constEnd(); ++it)
    {
        doc->writeStartElement(KXMLBoardJob);
        doc->writeAttribute(KXMLUniverse, QString::number(quint32(it.key() >> 32)));
        doc->writeAttribute(KXMLChannel, QString::number(quint32(it.key() & 0xFFFFFFFF)));
        if (!m_placedBy.value(it.key()).isEmpty())
            doc->writeAttribute(KXMLBoardProfile, m_placedBy.value(it.key()));
        if (it.value().isValid())
        {
            doc->writeAttribute(KXMLTarget, typeToString(it.value().type));
            doc->writeAttribute(KXMLID, QString::number(it.value().id));
        }
        doc->writeEndElement();
    }
    for (auto it = m_boardBank.constBegin(); it != m_boardBank.constEnd(); ++it)
    {
        doc->writeStartElement(KXMLBoardBank);
        doc->writeAttribute(KXMLUniverse, QString::number(it.key()));
        doc->writeAttribute(KXMLBoardFirst, QString::number(it.value()));
        doc->writeEndElement();
    }
    m_encoderBank->saveXML(doc);
    m_surfacePages->saveXML(doc);
    doc->writeEndElement();
    return true;
}

bool ControlMap::loadXML(QXmlStreamReader &root)
{
    if (root.name() != KXMLQLCControlMap)
    {
        qWarning() << Q_FUNC_INFO << "Control Map node not found";
        return false;
    }
    m_placed.clear();
    m_placedBy.clear();
    m_boardBank.clear();
    m_bindings.clear();
    m_padControls.clear();
    m_kept.clear();
    m_stopExtra.clear();
    m_step.clear();
    m_down.clear();
    m_fired.clear();
    m_pressed.clear();
    m_estopHeld.clear();
    m_estopFlagged.clear();
    m_swallow.clear();
    m_swallowAt.clear();
    m_swallowSeen.clear();
    m_blockedHeld.clear();
    m_heldStarted.clear();
    m_blinking.clear();
    m_blinkLeft = 0;
    m_lampSent.clear();
    m_widened.clear();
    m_heldSongs.clear();
    m_songCues.clear();
    m_placeHomes.clear();
    m_encoderBank->reset();
    m_surfacePages->reset();
    // The light a ready control shows; a file that says nothing: dim.
    m_dimWhenReady = root.attributes().value(KXMLLights).toString() != QStringLiteral("onoff");
    auto guardOf = [&root](const QString &name) {
        const QString v = root.attributes().value(name).toString();
        return v == QLatin1String("on") ? int(GuardOn) : v == QLatin1String("off") ? int(GuardOff) : int(GuardAuto);
    };
    m_shiftStopBoards.clear();
    /* A show from before board Q392: one ShiftStop for every board. Its
       word goes to every board with a Shift key, so nothing changes by
       itself (a board's own StopGuard below, if any, is its own). */
    if (const int legacy = guardOf(KXMLShiftStop); legacy != GuardAuto)
        for (const QString &file : SurfaceLayout::builtInFiles())
        {
            const SurfaceLayout l = SurfaceLayout::fromFile(file);
            if (l.isValid() && l.shiftChannel() != 0xFFFFFFFF && l.stopChord().isEmpty())
                m_shiftStopBoards.insert(l.profileName(), legacy);
        }
    m_shiftRelease = guardOf(KXMLShiftRelease);
    bool okList = false;
    const quint32 runList = root.attributes().value(KXMLRunList).toUInt(&okList);
    const quint32 wasList = m_runTabList;
    m_runTabList = okList ? runList : 0xFFFFFFFF;
    while (root.readNextStartElement())
    {
        if (root.name() == KXMLQLCEncoderBank)
        {
            m_encoderBank->loadXML(root);
            continue;
        }
        if (root.name() == KXMLQLCSurfacePageSet)
        {
            m_surfacePages->loadXML(root);
            continue;
        }
        if (root.name() == KXMLStopGuard)
        {
            const QXmlStreamAttributes a = root.attributes();
            const QString board = a.value(KXMLStopGuardBoard).toString();
            const QString v = a.value(KXMLStopGuardShift).toString();
            if (!board.isEmpty() && (v == QLatin1String("on") || v == QLatin1String("off")))
                m_shiftStopBoards.insert(board, v == QLatin1String("on") ? int(GuardOn) : int(GuardOff));
            root.skipCurrentElement();
            continue;
        }
        if (root.name() == KXMLBoardJob || root.name() == KXMLBoardBank)
        {
            const QXmlStreamAttributes a = root.attributes();
            const quint32 u = a.value(KXMLUniverse).toUInt();
            if (root.name() == KXMLBoardBank)
            {
                // Never below the first group; past the last it is clamped where used (bankOffset()).
                const int first = qMax(0, a.value(KXMLBoardFirst).toInt());
                if (first > 0)
                    m_boardBank.insert(u, first);
            }
            else
            {
                Target t;
                TargetType type = FunctionTarget;
                bool okId = false;
                const quint32 id = a.value(KXMLID).toUInt(&okId);
                if (a.hasAttribute(KXMLTarget) && stringToType(a.value(KXMLTarget).toString(), &type) && okId)
                    t = Target{ type, id };
                /* A mixer board's strips (the P1-M's, the X-Touch's) were given
                   the show's groups in order before 0.6.0; now a strip is a group
                   master only by a person's choice (BoardTransport). The groups an
                   older show has on its strips stay there as its own jobs (their
                   bindings are kept), no longer the board's to page; a strip held
                   empty is just free. */
                const bool groupStrip = !t.isValid() || t.type == GroupLevelTarget || t.type == FlashGroupTarget;
                if (groupStrip && SurfaceLayout::forProfile(a.value(KXMLBoardProfile).toString()).strips().count() > 0)
                {
                    root.skipCurrentElement();
                    continue;
                }
                m_placed.insert(key(u, a.value(KXMLChannel).toUInt()), t);
                m_placedBy.insert(key(u, a.value(KXMLChannel).toUInt()), a.value(KXMLBoardProfile).toString());
            }
            root.skipCurrentElement();
            continue;
        }
        if (root.name() != KXMLTrigger)
        {
            root.skipCurrentElement();
            continue;
        }
        const QXmlStreamAttributes attrs = root.attributes();
        Binding b;
        bool okU = false, okC = false, okI = false;
        if (attrs.hasAttribute(KXMLKey))
        {
            const QKeySequence seq = QKeySequence::fromString(attrs.value(KXMLKey).toString(),
                                                              QKeySequence::PortableText);
            b.universe = KeyboardUniverse;
            b.channel = seq.count() == 1 ? keyChannel(seq[0].key(), seq[0].keyboardModifiers()) : 0;
            okU = true;
            okC = b.channel != 0;
        }
        else if (attrs.hasAttribute(KXMLPad))
        {
            /* The pad's RT (Q439). Another pad control (a newer build's) is
               read as no control here: kept as it came, below. */
            b.universe = PadUniverse;
            b.channel = attrs.value(KXMLPad) == KXMLPadRt ? PadRtChannel : 0xFFFFFFFF;
            okU = true;
            okC = b.channel == PadRtChannel;
        }
        else
        {
            b.universe = attrs.value(KXMLUniverse).toUInt(&okU);
            b.channel = attrs.value(KXMLChannel).toUInt(&okC);
        }
        b.target.id = attrs.value(KXMLID).toUInt(&okI);
        const bool okT = stringToType(attrs.value(KXMLTarget).toString(), &b.target.type);
        if (okT && b.target.type == SpotterStatusTarget)
        {
            if (attrs.hasAttribute(KXMLSpotterId))
            {
                b.target.id = attrs.value(KXMLSpotterId).toUInt(&okI);
            }
            else if (okI)
            {
                /* Saved by the first H4 builds (build 5772): ID is the place
                   in the spotter list. Marked, and made the spotter's id once
                   the show's spotters are in (resolveSpotterPlaces()). */
                b.target.id = b.target.id < kSpotterPlaceMark ? (b.target.id | kSpotterPlaceMark) : 0xFFFFFFFFu;
            }
        }
        if (okT && b.target.type == EmergencyStopTarget)
            okI = true;                 // the stop has no id: missing or bad is fine
        if (attrs.hasAttribute(KXMLMode) && !stringToMode(attrs.value(KXMLMode).toString(), &b.mode))
            b.mode = Toggle;
        // Its place (none in a show saved before places: everywhere).
        if (attrs.hasAttribute(KXMLScope))
        {
            bool okP = false;
            b.place.scope = stringToPlaceScope(attrs.value(KXMLScope).toString());
            b.place.id = attrs.value(KXMLScopeOf).toUInt(&okP);
            /* A song's key (Q422). None (a build before songs saved it
               back without one): a song that is not there, widened to its
               list by fixPlaces() -- wider, never everywhere. */
            if (b.place.scope == SectionPlace)
            {
                b.place.song = attrs.value(KXMLScopeKey).toString();
                bool okA = false;
                const quint32 anchor = attrs.value(KXMLScopeAnchor).toUInt(&okA);
                if (okA)
                    b.place.anchor = anchor;
                if (attrs.hasAttribute(KXMLScopeScheme))
                    b.place.scheme = int(ShowTree::stringToNumbering(attrs.value(KXMLScopeScheme).toString()));
            }
            if (b.place.scope == Everywhere)
            {
                b.place = Place();
            }
            else if (b.place.scope == NewerPlace || !okP)
            {
                /* A place this build does not know, or cannot read: kept,
                   disarmed (never fires) and saved back as it was -- never
                   everywhere, which would fire a one-cue trigger all show. */
                b.place.scope = NewerPlace;
                b.place.id = 0xFFFFFFFF;
                b.place.newerScope = attrs.value(KXMLScope).toString();
                b.place.song.clear();
                if (attrs.hasAttribute(KXMLScopeOf))
                    b.place.newerOf = attrs.value(KXMLScopeOf).toString();
                if (attrs.hasAttribute(KXMLScopeKey))
                    b.place.song = attrs.value(KXMLScopeKey).toString();
            }
        }
        // An attribute this build does not read: a newer build's meaning it can't run.
        static const QStringList known = { KXMLUniverse, KXMLChannel, KXMLKey, KXMLPad, KXMLTarget, KXMLID, KXMLMode,
                                           KXMLScope, KXMLScopeOf, KXMLScopeKey, KXMLScopeAnchor,
                                           KXMLScopeScheme, KXMLScopeHeld, KXMLSpotterId };
        bool unknownAttribute = false;
        QList<QPair<QString, QString>> unknownAttributes;
        for (const QXmlStreamAttribute &a : attrs)
            if (!known.contains(a.qualifiedName().toString()))
            {
                unknownAttribute = true;
                unknownAttributes << qMakePair(a.qualifiedName().toString(), a.value().toString());
            }
        // The stop stays armed; what a newer build added to it is saved back with it.
        if (okT && b.target.type == EmergencyStopTarget && !attrs.hasAttribute(KXMLPad))
            m_stopExtra = unknownAttributes;
        root.skipCurrentElement();
        if (b.target.type == EmergencyStopTarget)
        {
            b.target.id = 0;            // one stop: whatever id a file gave it
            b.place = Place();          // and always everywhere
        }
        if (isPad(b))
            b.mode = Toggle;            // the pad's RT acts one way (PadRun)
        if (okT && isJobType(b.target.type))
        {
            if (!jobMayHavePlace(b.target.type))
                b.place = Place();      // a console job is everywhere (Q424)
            if (!modesFor(b.target.type).contains(b.mode))
                b.mode = modesFor(b.target.type).first();
        }
        /* A target a newer build knows and this one doesn't (a ride, a job of
           Part B), or a known one with something this build does not read
           (Ride="Level": run as a plain trigger it would do the wrong
           thing): kept as it came, never armed, saved back (A6) -- dropped
           here, a show opened and saved on this build would lose it. */
        /* (Never the emergency stop: it stays armed whatever a newer build
           added to it -- a stop that does not fire is the worse failure.) */
        /* A song's trigger with songs off (songPlaces()): kept as it came,
           never armed, saved back unchanged -- no fix-up touches it. */
        const bool songOff = okT && b.place.scope == SectionPlace && !ShowTree::songPlaces()
                             && b.target.type != EmergencyStopTarget;
        /* On the pad, a control this build does not know (a newer build's),
           or anything but a hit on RT (a hand edit): kept, never armed --
           the pad's RT fires a hit and nothing else here (Q439). */
        const bool padOff = attrs.hasAttribute(KXMLPad) && (!okC || (okT && !padMayFire(b.target)));
        if ((!okT && attrs.hasAttribute(KXMLTarget))
            || (okT && unknownAttribute && b.target.type != EmergencyStopTarget) || songOff || padOff)
        {
            KeptTrigger kt;
            for (const QXmlStreamAttribute &a : attrs)
                kt.attributes << qMakePair(a.qualifiedName().toString(), a.value().toString());
            kt.hasControl = okU && okC;
            kt.universe = b.universe;
            kt.channel = b.channel;
            kt.control = okU && okC ? controlName(b.universe, b.channel)
                         : attrs.hasAttribute(KXMLPad) ? tr("Pad %1").arg(attrs.value(KXMLPad).toString())
                                                       : attrs.value(KXMLKey).toString();
            if (padOff && okC)
            {
                kt.why = tr("the pad's RT fires a hit only: kept, not used here");
            }
            else if (songOff)
            {
                kt.song = true;
                kt.why = tr("song places come in a later build: kept, not used here");
            }
            kt.target = okT && okI ? targetName(b.target)
                        : attrs.hasAttribute(KXMLID) ? tr("%1 %2").arg(attrs.value(KXMLTarget).toString(),
                                                                         attrs.value(KXMLID).toString())
                                                     : attrs.value(KXMLTarget).toString();
            m_kept << kt;
            continue;
        }
        // A trigger it cannot read (no control, no id): left out.
        if (!okU || !okC || !okI || !okT)
            continue;
        /* Blackout on a fader, a knob or an encoder (Q369): a key's job,
           whose every move would be a press. A show saved with one loads
           without it, said in the Board Log. */
        if (b.target.type == BlackoutTarget && !isKey(b) && isKnownContinuous(b.universe, b.channel))
        {
            const QString why = tr("Blackout on %1 dropped: it is a fader or knob, and Blackout takes a "
                                   "momentary key (every move would be a press). Give it a key in "
                                   "Control \u25b8 Control Surfaces\u2026.").arg(controlName(b.universe, b.channel));
            if (m_doc->surfaceSetup() != nullptr)
                m_doc->surfaceSetup()->boardLog()->note(b.universe, why);
            emit blocked(why);
            continue;
        }
        // A P1-M binding on its old SHIFT / TRACK panel notes goes to LATCH / FLIP.
        b.channel = p1mKeyNow(b.universe, b.channel);
        // One control per thing; one control may have several things (at
        // different places, or stepping through at one), never beside the stop.
        bool dup = false;
        for (const Binding &e : std::as_const(m_bindings))
            dup |= (e.target == b.target && isPad(e) == isPad(b))
                   || (e.universe == b.universe && e.channel == b.channel
                       && (e.target.type == EmergencyStopTarget || b.target.type == EmergencyStopTarget));
        if (!dup)
        {
            m_bindings.append(b);
            // Held when it was saved: held still, until its song is back with room.
            if (b.place.scope == SectionPlace && attrs.value(KXMLScopeHeld) == QLatin1String("1"))
            {
                HeldSong h;
                h.name = tr("in song %1").arg(b.place.song);
                m_heldSongs.insert(targetKey(b.target), h);
            }
        }
    }
    /* A hit on RT and a board control works in one place (Q440): a file that
       has two (a hand edit) keeps the board control's, said in the Board Log. */
    for (Binding &pb : m_bindings)
    {
        if (!isPad(pb) || pb.target.type != HitTarget)
            continue;
        for (const Binding &bb : std::as_const(m_bindings))
            if (bb.target == pb.target && !isPad(bb) && bb.place != pb.place)
            {
                // RT has no room at the board control's place: it keeps its own, said.
                bool noRoom = false;
                for (const Binding &o : std::as_const(m_bindings))
                    noRoom |= o.target != pb.target && o.universe == pb.universe && o.channel == pb.channel
                              && (o.place == bb.place || goShadows(o.target, o.place, pb.target, bb.place)
                                  || goShadows(pb.target, bb.place, o.target, o.place));
                if (noRoom)
                {
                    const QString note = tr("%1 is on Pad RT (R2) at %2 and on its board control at %3: Pad RT has "
                                            "another hit at the board control's place, so it keeps its own.")
                                             .arg(targetName(pb.target), placeName(pb.place), placeName(bb.place));
                    if (m_doc->surfaceSetup() != nullptr)
                        m_doc->surfaceSetup()->boardLog()->note(bb.universe, note);
                    break;
                }
                pb.place = bb.place;
                const QString why = tr("%1 was on Pad RT (R2) in another place than its board control: both now work %2.")
                                        .arg(targetName(pb.target), placeName(bb.place));
                if (m_doc->surfaceSetup() != nullptr)
                    m_doc->surfaceSetup()->boardLog()->note(bb.universe, why);
                break;
            }
    }
    changed(false);
    // Loaded on its own (not as part of a show): its places are checked now;
    // with a show, once the whole show is in (Doc::loaded).
    if (m_doc->loadStatus() != Doc::Loading)
    {
        resolveSpotterPlaces();
        fixPlaces();
    }
    resendFeedback();
    if (m_runTabList != wasList)
    {
        emit runTabListChanged(m_runTabList);
        emit armingChanged();
    }
    return true;
}
