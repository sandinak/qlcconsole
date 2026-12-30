/*
  Q Light Controller Plus
  deskrecord.cpp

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

#include <QSet>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QSettings>
#include <QTimer>
#include <QFile>
#include <QFileInfo>
#include <QUrl>
#include <QRegularExpression>
#include <climits>

#include "controllerkeepalive.h"
#include "programmercontroller.h"
#include "showtreecontroller.h"
#include "function.h"
#include "qlcinputprofile.h"
#include "qlcinputchannel.h"
#include "inputoutputmap.h"
#include "controllerjobs.h"
#include "ioplugincache.h"
#include "showoperate.h"
#include "showcontrol.h"
#include "controlmap.h"
#include "boardtransport.h"
#include "deskrecord.h"
#include "hitbuttons.h"
#include "surfacesetup.h"
#include "surfaceboardlog.h"
#include "inputpatch.h"
#include "qlcioplugin.h"
#include "universe.h"
#include "surfacelayout.h"
#include "surfacepages.h"
#include "surfaceautopatch.h"
#include "outputrulekeeper.h"
#include "doc.h"

namespace
{
const quint32 kInvalid = 0xFFFFFFFF;

quint64 controlKey(quint32 universe, quint32 channel)
{
    return (quint64(universe) << 32) | channel;
}

/* A settings key holds no '/' (QSettings' separator): as ControllerJobs. */
QString toKey(const QString &text)
{
    return QString::fromLatin1(QUrl::toPercentEncoding(text, ":-._ #@"));
}

QString fromKey(const QString &key)
{
    return QUrl::fromPercentEncoding(key.toLatin1());
}

const QLatin1String kFileRoot("ThisComputersDesk");
/* The boards seedDefaults() has seeded, by identity (beside the roles in
   the group, kept by save()). */
const QLatin1String kSeeded("seeded");
/* Roles a board waited on because another board held them ("identity|role"). */
const QLatin1String kDeferred("deferred");
/* The console jobs (Q431): an array of identity, device, plugin, channel, control, job. */
const QLatin1String kJobs("jobs");
/* The boards whose console jobs seedFor() has seeded, by identity. */
const QLatin1String kSeededJobs("seededJobs");
/* The boards given the console keys added later (Record into Cue, Update
   Cue: a board writes into a cue), by identity: a board seeded before them
   gets those two once, and the rest of its keys as the person left them. */
const QLatin1String kSeededCueJobs("seededCueJobs");
/* Show files this computer does not offer a move for again (Q433 B, Never). */
const QLatin1String kNeverOffer("neverOfferMove");
/* The .qlcdesk version this build writes: 2 adds the console jobs. */
const int kDeskFileVersion = 2;
/* App::startup(): DeskRecords made from now on hold their console keys. */
bool s_holdAtStart = false;
}

void DeskRecord::setHoldAtStart(bool hold)
{
    s_holdAtStart = hold;
}

DeskRecord::DeskRecord(Doc *doc, QObject *parent)
    : QObject(parent)
    , m_doc(doc)
{
    for (int r = 0; r < RoleCount; ++r)
    {
        m_universes[r] = kInvalid;
        m_lastUniverses[r] = kInvalid;
        m_lastState[r] = NotSet;
        m_lastPassthrough[r] = false;
        m_busking[r] = false;
    }
    m_holdLive = s_holdAtStart;
    m_elapsed.start();
    m_learnTimer = new QTimer(this);
    m_learnTimer->setSingleShot(true);
    connect(m_learnTimer, &QTimer::timeout, this, [this]() {
        if (m_learning)
            endLearn(tr("Learn stopped: nothing was pressed in %1 seconds.")
                         .arg(qMax(1, m_learnTimeoutMs / 1000)));
    });
    load();

    // A board set to Busking, or back to Show console.
    if (m_doc != nullptr && m_doc->hitButtons() != nullptr)
        connect(m_doc->hitButtons(), &HitButtons::changed, this, [this]() { portChanged(kInvalid); });
    // "STOP held. Press it again.", and the stop was made: no longer so.
    if (OutputRuleKeeper *k = m_doc != nullptr ? m_doc->outputRuleKeeper() : nullptr)
    {
        connect(k, &OutputRuleKeeper::emergencyStopStruck, this, [this]() { answerAll(m_stopSaid); });
        connect(k, &OutputRuleKeeper::emergencyStopEnded, this, [this]() { answerAll(m_releaseSaid); });
    }
    if (InputOutputMap *iom = m_doc != nullptr ? m_doc->inputOutputMap() : nullptr)
    {
        /* Where each role is follows the patch and the devices: a repatch
           moves it with its device (by identity, never by universe). */
        /* Q316: a port (re)opened or rebound -- a patch, a slot, Patch It,
           a show's IOMap -- may dump where its controls sit: the Grand
           Master's own one waits out the dump and picks up (portChanged()). */
        connect(iom, &InputOutputMap::inputPatchChanged, this, [this](quint32 u) { portChanged(u); });
        connect(iom, &InputOutputMap::inputSlotChanged, this, [this](quint32 u) { portChanged(u); });
        // A board given its profile: its type's default roles (seedDefaults()).
        connect(iom, &InputOutputMap::profileChanged, this, [this](quint32 u) { portChanged(u); });
        connect(iom, &InputOutputMap::offlinePatchesChanged, this, [this]() { portChanged(kInvalid, true); });
        // The board added by its type is this one: what was set on its drawing is its.
        connect(iom, &InputOutputMap::keptInputAdopted, this,
                [this](quint32 universe, const QString &pluginName, const QString &, quint32 line) {
            QLCIOPlugin *plugin = m_doc->ioPluginCache() != nullptr ? m_doc->ioPluginCache()->plugin(pluginName) : nullptr;
            if (plugin != nullptr)
                moveIdentity(boardIdentity(universe), ControllerJobs::deskIdentityOf(plugin, line));
        });
        connect(iom, &InputOutputMap::pluginConfigurationChanged, this, [this]() { portChanged(kInvalid, true); });
        connect(iom, &InputOutputMap::inputDeviceDisconnected, this, [this](quint32 universe) {
            /* The spotter's device gone: every hazard safe and disarmed at
               once, before anything else (Q352/Q353). */
            for (Role r : rolesOn(universe))
                if (isHazardRole(r))
                {
                    if (OutputRuleKeeper *k = m_doc->outputRuleKeeper())
                        k->disarmHazards(tr("%1 (the spotter's %2) was lost")
                                             .arg(m_bindings[r].device, roleName(r)));
                    break;
                }
            forgetHeld(universe);
            rebind();
        });
        /* A universe removed takes its patch with it (removeUniverse() says
           only universeRemoved): a role there is no longer live. */
        connect(iom, &InputOutputMap::universeAdded, this, [this]() { portChanged(kInvalid); });
        connect(iom, &InputOutputMap::universeRemoved, this, [this]() { portChanged(kInvalid); });
        // Passthrough on: the desk can't hear the universe (its input goes to DMX).
        connect(iom, &InputOutputMap::universePassthroughChanged, this, [this]() { portChanged(kInvalid); });
        // The show's Grand Master input moved: a console key never takes it.
        connect(iom, &InputOutputMap::showGrandMasterInputChanged, this, [this]() {
            if (!m_jobs.isEmpty())
                rebind();
        }, Qt::QueuedConnection);
        /* A replug: found again. Q316: the Grand Master waits to pick up
           only when its own device came back, never for a pad or another
           box on another universe (that would freeze a fade mid-show). */
        connect(iom, &InputOutputMap::inputDeviceConnected, this, [this](quint32 universe) {
            forgetHeld(universe);
            seedFor(universe, false);       // a board found: its roles, or the ones its predecessor held
            rebind();
            if (isLive(GrandMaster) && m_universes[GrandMaster] == universe)
                rearmGrandMaster();
        });
        /* The Grand Master's board given its feedback line (an auto-patch
           pairs it just after the input, when the motor was sent nowhere):
           its motor fader is sent the master now (the virtual bench,
           2026-11-27: the FaderPort plugged in was never sent it). */
        // A controller's setup let go of a board's lights: a Shift lamp it kept lit goes out.
        /* ... and the Grand Master's motor, sent the master again (a lamp
           test over, Send to Board Again on its chip). */
        connect(iom, &InputOutputMap::boardLampsReleased, this, [this](quint32 universe) {
            if (!m_shiftDown.contains(universe))
                shiftLampOff(universe);
            if (isLive(GrandMaster) && m_universes[GrandMaster] == universe)
                sendGrandMasterToMotor(true);
        });
        connect(iom, &InputOutputMap::feedbackPatchChanged, this, [this](quint32 universe) {
            if (isLive(GrandMaster) && m_universes[GrandMaster] == universe)
            {
                sendGrandMasterToMotor(true);       // the plug-in's re-arm, completed
                sendMotorAgainLater();
            }
        });
        /* A motor fader as the Grand Master follows the master when
           something else moves it (the footer, a VC slider, a fade). */
        connect(iom, &InputOutputMap::grandMasterValueChanged, this, [this](uchar) {
            if (!m_gmFromFader)
                sendGrandMasterToMotor();
        });
    }
    if (m_doc != nullptr)
    {
        /* A load opens the show's ports while it reads the file (the IOMap
           first), and the app paints meanwhile: the Grand Master hears
           nothing of the desk until it ends (grandMaster()), then waits. */
        connect(m_doc, &Doc::loading, this, [this]() {
            m_unlocked = false;
            /* A board's console keys wait for the whole show (its Control Map,
               then its Virtual Console, which the app loads after Doc::loaded):
               they are given, and checked, once it is ready (showReady()). */
            m_holdJobSeeding = true;
            m_showTaken.clear();        // the show's listeners are the next show's now
            rearmGrandMaster();
        });
        // A load: another patch, and the Grand Master waits to pick up.
        connect(m_doc, &Doc::loaded, this, [this]() {
            m_unlocked = false;
            if (m_learning)
                endLearn(tr("Learn stopped: another show was loaded."));
            forgetPatchUndo();
            m_moveUndo = MoveUndo();        // a move's Undo is of the show it moved from
            // Another show's patch: where a role was in the last one says nothing here.
            for (int r = 0; r < RoleCount; ++r)
                m_lastUniverses[r] = kInvalid;
            seedDefaults();
            rebind();
            rearmGrandMaster();
            // After the app has loaded the rest (the Virtual Console): one turn of the event loop.
            QTimer::singleShot(0, this, &DeskRecord::showReady);
        });
        /* Patch It's Undo is of the show it patched: never run against
           another one (it would clear that show's input, or remove its
           last universe). */
        connect(m_doc, &Doc::cleared, this, &DeskRecord::forgetPatchUndo);
        connect(m_doc, &Doc::cleared, this, [this]() {
            m_moveUndo = MoveUndo();
            if (!m_showTaken.isEmpty())
            {
                m_showTaken.clear();
                rebind();
            }
        });
        /* A learn open while the operator goes to Operate (or back) would
           take the next control touched: it ends with the mode. */
        connect(m_doc, &Doc::modeChanged, this, [this](Doc::Mode mode) {
            /* The mode decides whether the page keys act (jobProblemHere()):
               the console keys are worked out again. Back in Design a board's
               console keys that waited (seedJobsFor()) are given, and a key
               that a page key takes in Design is said, never silent. */
            // What was live in the mode just left (a queued re-check may run first).
            const QHash<quint64, QString> before = m_liveJobs;
            QTimer::singleShot(0, this, [this, mode, before]() {
                if (mode == Doc::Design)
                    seedFor(kInvalid, false);
                rebind();
                if (mode != Doc::Design)
                    return;
                QStringList off;
                for (auto it = before.constBegin(); it != before.constEnd(); ++it)
                    if (!m_liveJobs.contains(it.key()))
                        off << tr("%1 %2").arg(controlName(quint32(it.key() >> 32), quint32(it.key() & 0xFFFFFFFF)),
                                               jobName(it.value()));
                if (!off.isEmpty())
                {
                    off.sort();
                    emit said(tr("Design: %1 off here while the board's page keys act (each is a page key now); "
                                 "it works again in Operate.").arg(off.join(QStringLiteral(", "))));
                }
            });
            if (m_learning)
                endLearn(mode == Doc::Operate ? tr("Learn stopped: the show went to Operate.")
                                              : tr("Learn stopped: the mode changed."));
        });
        // Q319: a PIN set, changed or removed asks again for the next change.
        if (ShowOperate *op = m_doc->operateSettings())
            connect(op, &ShowOperate::settingsChanged, this, &DeskRecord::relock);
        if (ControlMap *cm = m_doc->controlMap())
        {
            connect(cm, &ControlMap::runTabListChanged, this, [this]() { emit goTargetChanged(goTargetText()); });
            /* The show's emergency stop learned on (or off) a console job's
               control: the stop keeps it (rebind()). Queued: never inside
               the map's own change. */
            connect(cm, &ControlMap::bindingsChanged, this, [this]() {
                if (!m_jobs.isEmpty())
                    rebind();
            }, Qt::QueuedConnection);
            // A page set chosen, the show's set used, a page key given: page keys always win.
            if (SurfacePages *sp = cm->surfacePages())
                connect(sp, &SurfacePages::setsChanged, this, [this]() {
                    if (!m_jobs.isEmpty())
                        rebind();
                }, Qt::QueuedConnection);
        }
        // A wake: the devices are found again; the Grand Master waits too.
        if (ProgrammerController *pc = m_doc->programmer())
            if (ControllerKeepAlive *ka = pc->controllerKeepAlive())
                connect(ka, &ControllerKeepAlive::systemStateChanged, this,
                        [this](ControllerKeepAlive::SystemState s) {
                            if (s == ControllerKeepAlive::Waking)
                                rearmGrandMaster();
                        });
    }
    seedDefaults();
    rebind();
    rearmGrandMaster();     // the app starting is a load
}

DeskRecord::~DeskRecord()
{
}

QList<DeskRecord::Role> DeskRecord::roles()
{
    return { Stop, GrandMaster, Go, Back, HazardHold, HazardArm, HazardKill, HazardLockout };
}

QString DeskRecord::roleName(Role role)
{
    switch (role)
    {
        case Stop:          return tr("STOP");
        case GrandMaster:   return tr("Grand Master");
        case Go:            return tr("GO");
        case Back:          return tr("Back");
        case HazardHold:    return tr("Hazard hold");
        case HazardArm:     return tr("Hazard arm");
        case HazardKill:    return tr("Hazard kill");
        case HazardLockout: return tr("Hazard lockout");
    }
    return QString();
}

QString DeskRecord::roleKey(Role role)
{
    switch (role)
    {
        case Stop:          return QStringLiteral("stop");
        case GrandMaster:   return QStringLiteral("gm");
        case Go:            return QStringLiteral("go");
        case Back:          return QStringLiteral("back");
        case HazardHold:    return QStringLiteral("hazardhold");
        case HazardArm:     return QStringLiteral("hazardarm");
        case HazardKill:    return QStringLiteral("hazardkill");
        case HazardLockout: return QStringLiteral("hazardlockout");
    }
    return QString();
}

QString DeskRecord::settingsGroup()
{
    return QStringLiteral("thisComputersDesk");
}

/*****************************************************************************
 * Settings (this computer's; never the show)
 *****************************************************************************/

void DeskRecord::load()
{
    QSettings s;
    s.beginGroup(settingsGroup());
    for (Role r : roles())
    {
        s.beginGroup(roleKey(r));
        Binding b;
        b.identity = fromKey(s.value(QStringLiteral("identity")).toString());
        b.device = s.value(QStringLiteral("device")).toString();
        b.plugin = s.value(QStringLiteral("plugin")).toString();
        bool ok = false;
        const quint32 ch = s.value(QStringLiteral("channel")).toUInt(&ok);
        b.channel = ok ? ch : kInvalid;
        b.control = s.value(QStringLiteral("control")).toString();
        b.on = s.value(QStringLiteral("on"), true).toBool();
        m_bindings[r] = b.isSet() ? b : Binding();
        s.endGroup();
    }
    m_jobs.clear();
    const int n = s.beginReadArray(kJobs);
    for (int i = 0; i < n; ++i)
    {
        s.setArrayIndex(i);
        Job j;
        j.identity = fromKey(s.value(QStringLiteral("identity")).toString());
        j.device = s.value(QStringLiteral("device")).toString();
        j.plugin = s.value(QStringLiteral("plugin")).toString();
        bool ok = false;
        const quint32 ch = s.value(QStringLiteral("channel")).toUInt(&ok);
        j.channel = ok ? ch : kInvalid;
        j.control = s.value(QStringLiteral("control")).toString();
        j.job = s.value(QStringLiteral("job")).toString();
        // A job a later build knows and this one doesn't is kept as it was (and never fires).
        if (j.isSet() && jobIndex(j.identity, j.channel) < 0)
            m_jobs << j;
    }
    s.endArray();
    s.endGroup();
}

void DeskRecord::save() const
{
    QSettings s;
    s.beginGroup(settingsGroup());
    // The roles and the jobs are written whole; the rest (seeded, deferred, never) stays.
    for (Role r : roles())
        s.remove(roleKey(r));
    s.remove(kJobs);
    s.beginWriteArray(kJobs, int(m_jobs.size()));
    for (int i = 0; i < m_jobs.size(); ++i)
    {
        const Job &j = m_jobs.at(i);
        s.setArrayIndex(i);
        s.setValue(QStringLiteral("identity"), toKey(j.identity));
        s.setValue(QStringLiteral("device"), j.device);
        s.setValue(QStringLiteral("plugin"), j.plugin);
        s.setValue(QStringLiteral("channel"), j.channel);
        s.setValue(QStringLiteral("control"), j.control);
        s.setValue(QStringLiteral("job"), j.job);
    }
    s.endArray();
    for (Role r : roles())
    {
        const Binding &b = m_bindings[r];
        if (!b.isSet())
            continue;
        s.beginGroup(roleKey(r));
        s.setValue(QStringLiteral("identity"), toKey(b.identity));
        s.setValue(QStringLiteral("device"), b.device);
        s.setValue(QStringLiteral("plugin"), b.plugin);
        s.setValue(QStringLiteral("channel"), b.channel);
        s.setValue(QStringLiteral("control"), b.control);
        s.setValue(QStringLiteral("on"), b.on);
        s.endGroup();
    }
    s.endGroup();
}

/*****************************************************************************
 * The record
 *****************************************************************************/

bool DeskRecord::anySet() const
{
    for (const Binding &b : m_bindings)
        if (b.isSet())
            return true;
    return false;
}

DeskRecord::State DeskRecord::state(Role role) const
{
    const Binding &b = m_bindings[role];
    if (!b.isSet())
        return NotSet;
    if (!b.on)
        return Off;
    if (m_universes[role] != kInvalid)
        return Live;
    if (m_busking[role])
        return Busking;
    return linesOf(b.identity).isEmpty() ? NotConnected : NotPatched;
}

bool DeskRecord::isBusking(quint32 universe) const
{
    const InputOutputMap *iom = m_doc != nullptr ? m_doc->inputOutputMap() : nullptr;
    const QString profile = iom != nullptr ? iom->boardProfileName(universe) : QString();
    return !profile.isEmpty() && m_doc->hitButtons() != nullptr && m_doc->hitButtons()->isBusking(profile);
}

quint32 DeskRecord::universeOf(Role role) const
{
    return state(role) == Live ? m_universes[role] : kInvalid;
}

QList<DeskRecord::Role> DeskRecord::rolesOn(quint32 universe) const
{
    QList<Role> out;
    const QString here = identityOfUniverse(universe);
    QString waitsFor;
    InputOutputMap *iom = m_doc != nullptr ? m_doc->inputOutputMap() : nullptr;
    if (here.isEmpty() && iom != nullptr)
        if (Universe *uni = iom->universe(universe))
            for (const Universe::OfflinePatch &rec : uni->offlinePatches())
                if (rec.tag == Universe::InputPatchTag && !rec.uid.isEmpty())
                    waitsFor = rec.uid;
    for (Role r : roles())
    {
        const Binding &b = m_bindings[r];
        if (!b.isSet() || !b.on)
            continue;
        if (m_universes[r] == universe)
        {
            out << r;
            continue;
        }
        /* Not live: its device gone, the universe waiting for it (no device
           of its own now). Its universe was this one, or the universe waits
           for a device of its name. */
        if (m_universes[r] == kInvalid && here.isEmpty()
            && (m_lastUniverses[r] == universe || (!waitsFor.isEmpty() && waitsFor == b.device)))
            out << r;
    }
    return out;
}

bool DeskRecord::isDeskControl(quint32 universe, quint32 channel, Role *role) const
{
    for (Role r : roles())
    {
        if (m_universes[r] == universe && m_bindings[r].channel == channel && m_bindings[r].isSet()
            && m_bindings[r].on)
        {
            if (role != nullptr)
                *role = r;
            return true;
        }
    }
    return false;
}

bool DeskRecord::deskControlOn(quint32 universe, quint32 channel, Role *role) const
{
    if (isDeskControl(universe, channel, role))
        return true;
    if (isBoardHere(universe))
        return false;
    const QString id = boardIdentity(universe);
    for (Role r : roles())
        if (!id.isEmpty() && m_bindings[r].isSet() && m_bindings[r].on && m_bindings[r].identity == id
            && m_bindings[r].channel == channel)
        {
            if (role != nullptr)
                *role = r;
            return true;
        }
    return false;
}

bool DeskRecord::deskJobOn(quint32 universe, quint32 channel, QString *job) const
{
    if (isDeskJobControl(universe, channel, job))
        return true;
    if (isBoardHere(universe))
        return false;
    const int i = jobIndex(boardIdentity(universe), channel);
    if (i >= 0 && job != nullptr)
        *job = m_jobs.at(i).job;
    return i >= 0;
}

QString DeskRecord::stateText(Role role) const
{
    const Binding &b = m_bindings[role];
    switch (state(role))
    {
        case NotSet:
            return tr("not set");
        case Off:
            return tr("%1 · %2 · off on this computer").arg(b.device, b.control);
        case Live:
        {
            QString uni;
            if (InputOutputMap *iom = m_doc->inputOutputMap())
                uni = iom->getUniverseNameByIndex(int(m_universes[role]));
            if (uni.isEmpty())
                uni = tr("Universe %1").arg(m_universes[role] + 1);
            return tr("%1 · %2 · on %3").arg(b.device, b.control, uni);
        }
        case NotPatched:
            if (isOnPassthrough(role))
                return tr("%1 is on a universe that passes its input through to DMX: "
                          "turn passthrough off there").arg(b.device);
            return tr("%1 is not patched in this show").arg(b.device);
        case NotConnected:
        {
            const QString why = awayReason(role);
            if (!why.isEmpty())
                return tr("%1 is not connected (%2)").arg(b.device, why.toLower());
            return tr("%1 is not connected").arg(b.device);
        }
        case Busking:
            return tr("%1 is set to Busking in this show").arg(b.device);
    }
    return QString();
}

void DeskRecord::awayChanged()
{
    rebind();           // the arm refusal's words follow
    emit changed();
}

QString DeskRecord::awayReason(Role role) const
{
    if (state(role) != NotConnected)
        return QString();
    return SurfaceAutoPatch::notExpectedReason(m_bindings[role].device, SurfaceAutoPatch::venueOf(m_doc));
}

bool DeskRecord::isLocked() const
{
    const ShowOperate *op = m_doc != nullptr ? m_doc->operateSettings() : nullptr;
    return op != nullptr && op->hasPin() && !m_unlocked;
}

bool DeskRecord::unlock(const QString &pin)
{
    const ShowOperate *op = m_doc != nullptr ? m_doc->operateSettings() : nullptr;
    if (op == nullptr || !op->hasPin())
        return true;
    if (!op->checkPin(pin))
        return false;
    m_unlocked = true;
    return true;
}

void DeskRecord::relock()
{
    m_unlocked = false;
}

QString DeskRecord::lockedText() const
{
    return tr("This computer's desk is locked by the show's PIN: enter it to change the desk.");
}

bool DeskRecord::changeAllowed()
{
    if (isLocked())
    {
        emit refused(lockedText());
        return false;
    }
    // Q319: one PIN, one change; the next one asks again.
    m_unlocked = false;
    return true;
}

bool DeskRecord::setBinding(Role role, const Binding &binding)
{
    if (!changeAllowed() || m_bindings[role] == binding)
        return false;
    if (m_bindings[role].identity != binding.identity)
        m_lastUniverses[role] = kInvalid;
    m_bindings[role] = binding.isSet() ? binding : Binding();
    save();
    rebind();
    emit changed();
    return true;
}

bool DeskRecord::assignRole(Role role, quint32 universe, quint32 channel, QString *why)
{
    InputOutputMap *iom = m_doc != nullptr ? m_doc->inputOutputMap() : nullptr;
    const QString id = boardIdentity(universe);
    auto refuse = [why](const QString &text) {
        if (why != nullptr)
            *why = text;
        return false;
    };
    if (iom == nullptr || id.isEmpty())
        return refuse(tr("That board is not patched here."));
    if (isLocked())
    {
        emit refused(lockedText());
        return refuse(lockedText());
    }
    /* A board that is not plugged in is set up ahead of time. It never takes
       a role from one that works now: the desk would be left with no GO, or
       no STOP, until the other board came. */
    if (!isBoardHere(universe) && isLive(role))
        return refuse(tr("%1 is on %2, which is plugged in now. Plug this board in to move it here.")
                          .arg(roleName(role), m_bindings[role].device));
    bool known = false;
    const bool fader = isFaderOnProfile(universe, channel, &known);
    if (known && fader != takesFader(role))
        return refuse(takesFader(role) ? tr("The Grand Master takes a fader.") : tr("%1 takes a button.").arg(roleName(role)));
    // No profile line for it: the board's drawing says (Q368: never a key or an endless encoder).
    if (role == GrandMaster && !grandMasterRefusal(universe, channel).isEmpty())
        return refuse(grandMasterRefusal(universe, channel));
    if (role != Stop && isShowStop(universe, channel))
        return refuse(tr("That control is the show's emergency stop."));
    Binding b;
    b.identity = id;
    deviceOn(universe, &b.plugin, &b.device);
    b.channel = channel;
    b.control = controlName(universe, channel);
    b.on = true;
    // Another role on this control gives it up.
    for (Role r : roles())
        if (r != role && m_bindings[r].isSet() && m_bindings[r].identity == id && m_bindings[r].channel == channel)
        {
            m_bindings[r] = Binding();
            m_lastUniverses[r] = kInvalid;
        }
    m_unlocked = false;
    if (m_bindings[role] == b)
    {
        save();
        rebind();
        emit changed();
        return true;
    }
    if (m_bindings[role].identity != b.identity)
        m_lastUniverses[role] = kInvalid;
    m_bindings[role] = b;
    save();
    rebind();
    if (role == GrandMaster)
        rearmGrandMaster();     // it picks up before it moves the master
    emit changed();
    return true;
}

bool DeskRecord::clear(Role role)
{
    return setBinding(role, Binding());
}

bool DeskRecord::setOn(Role role, bool on)
{
    if (!m_bindings[role].isSet() || m_bindings[role].on == on)
        return false;
    Binding b = m_bindings[role];
    b.on = on;
    return setBinding(role, b);
}

/*****************************************************************************
 * Devices and the show's patch
 *****************************************************************************/

QString DeskRecord::identityOfUniverse(quint32 universe) const
{
    InputOutputMap *iom = m_doc != nullptr ? m_doc->inputOutputMap() : nullptr;
    if (iom == nullptr || universe >= iom->universesCount())
        return QString();
    InputPatch *ip = iom->inputPatch(universe);
    if (ip == nullptr || ip->plugin() == nullptr)
        return QString();
    /* A patch whose line is not there now (the device's list shrank under
       it) names no device: its inputName() is "None", and "midi:None" was
       seeded as a board on the bench (2026-11-27). */
    if (ip->input() == QLCIOPlugin::invalidLine() || ip->input() >= quint32(ip->plugin()->inputs().size()))
        return QString();
    return ControllerJobs::deskIdentityFor(ip->plugin()->name(), ip->inputName(),
                                           ip->plugin()->inputDeviceLocation(ip->input()));
}

bool DeskRecord::isBoardHere(quint32 universe) const
{
    const InputOutputMap *iom = m_doc != nullptr ? m_doc->inputOutputMap() : nullptr;
    return iom != nullptr && iom->isInputHere(universe);
}

QString DeskRecord::boardIdentity(quint32 universe) const
{
    const InputOutputMap *iom = m_doc != nullptr ? m_doc->inputOutputMap() : nullptr;
    Universe::OfflinePatch kept;
    if (iom == nullptr || !iom->keptInput(universe, &kept))
        return identityOfUniverse(universe);
    const QString id = ControllerJobs::deskIdentityFor(kept.plugin, kept.uid, QString());
    /* Where a port has an address of its own (Linux: "midi:X-Touch@28:0"),
       the address this computer last knew the board by. */
    QStringList known;
    for (Role r : roles())
        known << m_bindings[r].identity;
    for (const Job &j : m_jobs)
        known << j.identity;
    if (!known.contains(id))
        for (const QString &k : std::as_const(known))
            if (k.startsWith(id + QLatin1Char('@')))
                return k;
    return id;
}

void DeskRecord::deviceOn(quint32 universe, QString *plugin, QString *device) const
{
    const InputOutputMap *iom = m_doc != nullptr ? m_doc->inputOutputMap() : nullptr;
    const InputPatch *ip = iom != nullptr && iom->isInputHere(universe) ? iom->inputPatch(universe) : nullptr;
    Universe::OfflinePatch kept;
    if (ip == nullptr && iom != nullptr)
        iom->keptInput(universe, &kept);
    *plugin = ip != nullptr ? ip->plugin()->name() : kept.plugin;
    *device = ControllerJobs::midiModelName(ip != nullptr ? ip->inputName() : kept.uid);
}

bool DeskRecord::isFirstTime(quint32 universe) const
{
    const QString id = boardIdentity(universe);
    if (id.isEmpty() || isBoardHere(universe))
        return false;
    for (const QString &s : seededDevices())
        if (s == id || s.startsWith(id + QLatin1Char('@')))
            return false;
    return true;
}

QHash<quint32, QString> DeskRecord::jobsWaiting(quint32 universe) const
{
    QHash<quint32, QString> out;
    if (!isFirstTime(universe) || isBusking(universe))
        return out;
    const SurfaceLayout l = layoutOf(universe);
    if (!l.isValid())
        return out;
    for (const SurfaceLayout::Role &lr : l.roles())
        for (Role r : roles())
            if (lr.seed && roleKey(r) == lr.role && !m_bindings[r].isSet())
                out.insert(lr.channel, roleName(r));
    if (!QSettings().value(settingsGroup() + QLatin1Char('/') + kSeededJobs).toStringList().contains(boardIdentity(universe)))
        for (const SurfaceLayout::Role &lr : l.consoleRoles())
        {
            ControlMap::Target t;
            if (lr.seed && ControlMap::consoleJobFromRole(lr.role, &t) && !out.contains(lr.channel))
                out.insert(lr.channel, jobName(ControlMap::consoleJobKey(t)));
        }
    return out;
}

bool DeskRecord::giveDefaultJobs(quint32 universe)
{
    if (isBoardHere(universe) || isLocked())
        return false;
    const SurfaceLayout l = layoutOf(universe);
    const QString id = boardIdentity(universe);
    if (!l.isValid() || id.isEmpty())
        return false;
    const QString settingsKey = settingsGroup() + QLatin1Char('/') + kSeededJobs;
    QStringList seededJobs = QSettings().value(settingsKey).toStringList();
    const int before = seededJobs.size();
    const bool any = seedJobsFor(universe, id, l.consoleRoles(), &seededJobs);
    if (seededJobs.size() != before)
        QSettings().setValue(settingsKey, seededJobs);
    if (any)
    {
        save();
        rebind();
        emit changed();
    }
    return any;
}

void DeskRecord::moveIdentity(const QString &from, const QString &to)
{
    if (from.isEmpty() || to.isEmpty() || from == to)
        return;
    bool any = false;
    for (Role r : roles())
        if (m_bindings[r].isSet() && m_bindings[r].identity == from)
        {
            m_bindings[r].identity = to;
            m_lastUniverses[r] = kInvalid;
            any = true;
        }
    // What was set for it here, ahead of time, over what the other name had on the same key.
    QList<Job> moved, rest;
    for (Job j : std::as_const(m_jobs))
        if (j.identity == from)
        {
            j.identity = to;
            moved << j;
        }
        else
        {
            rest << j;
        }
    if (!moved.isEmpty())
    {
        m_jobs.clear();
        for (const Job &j : std::as_const(rest))
        {
            bool over = false;
            for (const Job &m : std::as_const(moved))
                over = over || (j.identity == to && (j.channel == m.channel || j.job == m.job));
            if (!over)
                m_jobs << j;
        }
        m_jobs << moved;
        any = true;
    }
    for (const char *k : { kSeededJobs.latin1(), kSeededCueJobs.latin1() })
    {
        const QString key = settingsGroup() + QLatin1Char('/') + QLatin1String(k);
        QStringList l = QSettings().value(key).toStringList();
        if (l.removeAll(from) == 0)
            continue;
        if (!l.contains(to))
            l << to;
        QSettings().setValue(key, l);
    }
    if (any)
        save();
}

QList<QPair<QLCIOPlugin *, quint32>> DeskRecord::linesOf(const QString &identity) const
{
    QList<QPair<QLCIOPlugin *, quint32>> out;
    if (identity.isEmpty() || m_doc == nullptr || m_doc->ioPluginCache() == nullptr)
        return out;
    for (QLCIOPlugin *plugin : m_doc->ioPluginCache()->plugins())
    {
        if (plugin == nullptr || (plugin->capabilities() & QLCIOPlugin::Input) == 0)
            continue;
        const QStringList lines = plugin->inputs();
        for (int l = 0; l < lines.size(); ++l)
            if (ControllerJobs::deskIdentityFor(plugin->name(), lines.at(l),
                                                plugin->inputDeviceLocation(quint32(l))) == identity)
                out << qMakePair(plugin, quint32(l));
    }
    return out;
}

void DeskRecord::rebind()
{
    InputOutputMap *iom = m_doc != nullptr ? m_doc->inputOutputMap() : nullptr;
    quint32 was[RoleCount];
    for (int r = 0; r < RoleCount; ++r)
    {
        was[r] = m_universes[r];
        m_universes[r] = kInvalid;
        m_busking[r] = false;
    }
    if (iom != nullptr && anySet())
    {
        // The identity on each universe's input, worked out once a pass.
        QHash<quint32, QString> ids;
        for (quint32 u = 0; u < iom->universesCount(); ++u)
            ids.insert(u, identityOfUniverse(u));
        for (Role r : roles())
        {
            const Binding &b = m_bindings[r];
            if (!b.isSet())
                continue;
            /* The first universe with its device (two of one name: the
               first, and warned). A universe passing its input through to
               DMX never says inputValueChanged: the desk can't hear it there. */
            for (quint32 u = 0; u < iom->universesCount(); ++u)
            {
                if (ids.value(u) == b.identity && !iom->getUniversePassthrough(int(u)))
                {
                    // A board played live has no GO, Back or Grand Master; its STOP and hazard keys stay.
                    m_busking[r] = r != Stop && !isHazardRole(r) && isBusking(u);
                    if (!m_busking[r])
                        m_universes[r] = u;
                    break;
                }
            }
        }
    }
    /* A Grand Master on a button or an endless encoder (board Q368: a
       slider or a knob only) -- from an earlier build, or learned before
       the board had its profile: a press would jump the stage to full and
       its release to black; an encoder's relative values are no level. It
       is never live there, and the Board Log and the footer say why. It is
       forgotten only when the profile and the board's drawing agree: a
       profile set wrong for a moment (a repatch, a user's copy) must not
       erase this computer's Grand Master for good. */
    if (m_universes[GrandMaster] != kInvalid
        && !grandMasterRefusal(m_universes[GrandMaster], m_bindings[GrandMaster].channel).isEmpty())
    {
        const quint32 u = m_universes[GrandMaster];
        const quint32 ch = m_bindings[GrandMaster].channel;
        const QString name = controlName(u, ch);
        const bool button = isKnownButton(u, ch);
        const bool agreed = kindsAgreeNotForGrandMaster(u, ch);
        const QString what = button
            ? tr("it is a button, and the Grand Master takes a fader or a knob (a press would jump the "
                 "stage to full, its release to black)")
            : tr("it is an endless encoder, and the Grand Master takes a fader or a knob (an encoder "
                 "sends steps, not a level)");
        m_universes[GrandMaster] = kInvalid;
        QString why;
        if (agreed)
        {
            m_bindings[GrandMaster] = Binding();
            m_lastUniverses[GrandMaster] = kInvalid;
            save();
            why = tr("Grand Master on %1 dropped: %2. Give it a fader in File \u25b8 Control "
                     "Surfaces\u2026 \u25b8 All Surfaces \u25b8 Options.").arg(name, what);
        }
        else
        {
            why = tr("Grand Master on %1 not used: %2. Kept for when its board says otherwise; give it a "
                     "fader in Control \u25b8 Control Surfaces\u2026 \u25b8 All Surfaces \u25b8 Options.").arg(name, what);
        }
        const QString noteKey = QStringLiteral("%1|%2|%3").arg(m_bindings[GrandMaster].identity).arg(u).arg(ch);
        if (agreed || noteKey != m_gmRefusedNoted)
        {
            m_gmRefusedNoted = agreed ? QString() : noteKey;
            if (SurfaceSetup *ss = m_doc->surfaceSetup())
                ss->boardLog()->note(u, why);
            emit refused(why);
        }
    }
    for (int r = 0; r < RoleCount; ++r)
        if (m_universes[r] != kInvalid)
            m_lastUniverses[r] = m_universes[r];
    /* The console jobs (Q431): live where their board is on a universe's
       input, as a role is. Never over a live role's control, the board's
       Shift, its stop chord or the show's emergency stop (that stays the
       show's: the e-stop is never taken), and a Shift+ job only on a board
       with a Shift: such a job is kept and said, never fired. */
    const QHash<quint64, QString> wasJobs = m_liveJobs;
    m_liveJobs.clear();
    // The app's start: none live until a show is ready (showReady()).
    if (iom != nullptr && !m_jobs.isEmpty() && !m_holdLive)
    {
        QHash<QString, quint32> uniOf;
        for (quint32 u = 0; u < iom->universesCount(); ++u)
        {
            if (iom->getUniversePassthrough(int(u)))
                continue;
            const QString id = identityOfUniverse(u);
            if (!id.isEmpty() && !uniOf.contains(id))
                uniOf.insert(id, u);
        }
        for (const Job &j : std::as_const(m_jobs))
        {
            const auto it = uniOf.constFind(j.identity);
            ControlMap::Target t;
            if (it == uniOf.constEnd() || !ControlMap::consoleJobFromKey(j.job, &t))
                continue;
            const quint32 u = it.value();
            const quint64 k = controlKey(u, j.channel);
            if (m_liveJobs.contains(k))
                continue;
            /* Disarmed, never fired, and said once in the Board Log: a page
               key brought by a page set (a set chosen, the show's set, a key
               given), the show's Grand Master input, a role learned there. */
            const QString problem = jobProblemHere(u, j.channel, t);
            if (!problem.isEmpty())
            {
                const QString noted = j.identity + QLatin1Char('|') + QString::number(j.channel) + QLatin1Char('|') + problem;
                if (!m_disarmedNoted.contains(noted))
                {
                    m_disarmedNoted.insert(noted);
                    if (SurfaceSetup *ss = m_doc->surfaceSetup())
                        ss->boardLog()->note(u, tr("This computer's %1 on %2 is off here: %3")
                                                    .arg(jobName(j.job), j.control, problem));
                }
                continue;
            }
            m_liveJobs.insert(k, j.job);
            // On again: a later turn-off for the same reason is said again.
            const QString prefix = j.identity + QLatin1Char('|') + QString::number(j.channel) + QLatin1Char('|');
            for (const QString &n : QSet<QString>(m_disarmedNoted))
                if (n.startsWith(prefix))
                    m_disarmedNoted.remove(n);
        }
    }
    applyStatic();
    updateConnections();

    /* Q316: a Grand Master that becomes live here (an import, the On tick,
       a repatch, another fader) waits to pick up, as a learned one does:
       it never jumps the stage from where its fader sits. */
    QString gmKey;
    if (isLive(GrandMaster))
        gmKey = QStringLiteral("%1|%2|%3").arg(m_bindings[GrandMaster].identity)
                    .arg(m_universes[GrandMaster]).arg(m_bindings[GrandMaster].channel);
    if (!gmKey.isEmpty() && gmKey != m_gmLiveKey)
    {
        m_gmPickup.rearmFromHand(-1);
        notifyGrandMasterWaiting();
    }
    m_gmLiveKey = gmKey;

    /* Moved, or plugged in / unplugged with no universe of its own
       (NotPatched <-> NotConnected): state() reads the devices live, so it
       is compared with what the last pass said. */
    bool moved = false;
    for (int r = 0; r < RoleCount; ++r)
    {
        const State st = state(Role(r));
        /* Not patched, then on a passthrough universe (or off it again):
           one state, but what it says (and the chip's colour) changed. */
        const bool pass = isOnPassthrough(Role(r));
        moved = moved || was[r] != m_universes[r] || m_lastState[r] != st || m_lastPassthrough[r] != pass;
        m_lastState[r] = st;
        m_lastPassthrough[r] = pass;
    }
    moved = moved || wasJobs != m_liveJobs;
    checkHazardRolesLost();
    // The Hold let go and the Kill reach the output from the input thread.
    if (OutputRuleKeeper *k = m_doc != nullptr ? m_doc->outputRuleKeeper() : nullptr)
    {
        k->setHazardControls(isLive(HazardHold) ? m_universes[HazardHold] : UINT_MAX,
                             m_bindings[HazardHold].channel,
                             isLive(HazardKill) ? m_universes[HazardKill] : UINT_MAX,
                             m_bindings[HazardKill].channel);
        /* A Hazard kill this computer has that nobody can press: nothing is
           armed until it can be (or it is cleared), from a key or a phone. */
        k->setArmRefusal(m_bindings[HazardKill].isSet() && !isLive(HazardKill)
                             ? tr("Hazard kill can't be pressed (%1)").arg(stateText(HazardKill))
                             : QString());
    }
    if (moved)
        emit changed();
}

void DeskRecord::checkHazardRolesLost()
{
    QString lost;
    for (Role r : { HazardHold, HazardArm, HazardKill })
    {
        const bool live = isLive(r);
        if (m_hazardWasLive[r] && !live && lost.isEmpty())
            lost = m_bindings[r].isSet() ? tr("%1 (the spotter's %2) is no longer reachable")
                                               .arg(m_bindings[r].device, roleName(r))
                                         : tr("the spotter's %1 was cleared").arg(roleName(r));
        m_hazardWasLive[r] = live;
    }
    if (!lost.isEmpty() && m_doc != nullptr && m_doc->outputRuleKeeper() != nullptr)
        m_doc->outputRuleKeeper()->disarmHazards(lost);
}

QString DeskRecord::learnRefusal(Role role, quint32 universe, quint32 channel) const
{
    if (universe == ControlMap::KeyboardUniverse)
        return isHazardRole(role)
                   ? tr("The computer keyboard can't be the %1: anyone at the desk can press a key, and a "
                        "held key is lost when another window takes the keyboard. Learn it on a button of "
                        "the spotter's own device.").arg(roleName(role))
                   : QString();
    // The Grand Master: a slider or a knob, never a key or an endless encoder (Q368).
    if (role == GrandMaster && m_doc != nullptr)
    {
        const QString gm = grandMasterRefusal(universe, channel);
        if (!gm.isEmpty())
            return gm;
    }
    const QString id = identityOfUniverse(universe);
    const QString name = m_doc != nullptr ? controlName(universe, channel) : QString();
    // A board's Shift is a modifier: a stop on it would stop on a bare Shift.
    if (role == Stop && m_doc != nullptr)
    {
        const quint32 shift = layoutOf(universe).shiftChannel();
        if (shift != kInvalid && shift == channel)
            return tr("%1 is this board's Shift: the STOP can't be on a modifier. Choose another control.")
                .arg(name);
    }
    for (Role r : roles())
    {
        if (r == role || !m_bindings[r].isSet() || m_bindings[r].identity != id || m_bindings[r].channel != channel)
            continue;
        // A hazard role shares no control: not GO's, Back's, a STOP's nor
        // another hazard role's (Hold on Kill's would lose the Kill).
        const bool clash = isHazardRole(role) || isHazardRole(r);
        if (clash)
            return tr("%1 is this computer's %2: the %3 can't share a control with it. Choose another control.")
                .arg(name, roleName(r), isHazardRole(role) ? roleName(role) : roleName(r));
    }
    if (!isHazardRole(role))
        return QString();
    /* Hold and Arm only from a device on a cable (second review, 5): a
       network input (OSC, Art-Net, sACN, the web) never says it went
       away, so a lost Hold would never let go. A Kill may come from
       anything. */
    if (role != HazardKill && m_doc != nullptr && m_doc->inputOutputMap() != nullptr)
        if (InputPatch *ip = m_doc->inputOutputMap()->inputPatch(universe))
            if (ip->plugin() != nullptr)
            {
                /* Over the air too (third review N3): an ENTTEC Wing is UDP
                   whatever its lines say; a CoreMIDI network session or a
                   Bluetooth MIDI device is MIDI over a link that can drop. */
                const QString line = ip->inputName().toLower();
                const bool wireless = ip->plugin()->name() == QLatin1String("ENTTEC Wing")
                                      || line.contains(QLatin1String("network session"))
                                      || line.contains(QLatin1String("network midi"))
                                      || line.contains(QLatin1String("rtp"))
                                      || line.contains(QLatin1String("bluetooth"))
                                      || line.contains(QRegularExpression(QStringLiteral("\\bble\\b")));
                if (!ip->plugin()->linesAreHardware() || wireless)
                    return tr("%1 comes over the network or the air (%2): a link that drops never says "
                              "the button was let go, so it can't hold or arm a hazard. Use a button on a "
                              "device plugged into this computer (USB, MIDI cable). The Hazard kill may be "
                              "anything.").arg(name, ip->plugin()->name());
            }
    // The show's own GO, Back or stop on this control.
    if (ControlMap *cm = m_doc != nullptr ? m_doc->controlMap() : nullptr)
        for (const ControlMap::Binding &b : cm->bindingsOn(universe, channel))
            switch (b.target.type)
            {
                case ControlMap::CueListTarget:
                case ControlMap::CueTarget:
                case ControlMap::CueListBackTarget:
                case ControlMap::EmergencyStopTarget:
                    return tr("%1 is this show's %2: the %3 can't share a control with a GO, a Back or a "
                              "stop. Choose another control.").arg(name, cm->targetName(b.target), roleName(role));
                case ControlMap::SpotterStatusTarget:
                    // A spotter's lamp: its light must have one source, never a hazard key's too.
                    return tr("%1 shows a spotter's status (%2): the %3 can't share it. Choose another "
                              "control.").arg(name, cm->targetName(b.target), roleName(role));
                default:
                    break;
            }
    return QString();
}

QString DeskRecord::hazardDeviceNote() const
{
    if (!m_bindings[Go].isSet())
        return QString();
    QStringList shared;
    for (Role r : { HazardHold, HazardArm, HazardKill })
        if (m_bindings[r].isSet() && m_bindings[r].identity == m_bindings[Go].identity)
            shared << roleName(r);
    if (shared.isEmpty())
        return QString();
    return tr("%1 on %2, the same device as GO. That works, but the spotter's controls are safer on a "
              "device of their own, away from the operator's hands.")
        .arg(shared.join(QStringLiteral(", ")), m_bindings[Go].device);
}

QList<DeskRecord::Role> DeskRecord::deadHazardRoles() const
{
    QList<Role> out;
    const OutputRuleKeeper *k = m_doc != nullptr ? m_doc->outputRuleKeeper() : nullptr;
    if (k == nullptr)
        return out;
    auto dead = [this](Role r) { return m_bindings[r].isSet() && !isLive(r); };
    if (!dead(HazardHold) && !dead(HazardArm) && !dead(HazardKill))
        return out;
    const QList<quint32> hazards = k->hazards();
    bool burst = false, running = false;
    for (quint32 id : hazards)
        if (k->spottersOf(id).contains(OutputRuleKeeper::kBoardOperator)
            || k->spotterPlan().listIn(id, OutputRuleKeeper::ShowMode::Rehearsal).contains(OutputRuleKeeper::kBoardOperator))
        {
            (k->isBurstHazard(id) ? burst : running) = true;
            // One its spotters must hold needs the desk's hold as well.
            burst = burst || k->mustHold(id);
        }
    if (burst && dead(HazardHold))
        out << HazardHold;
    if (running && dead(HazardArm))
        out << HazardArm;
    if (!hazards.isEmpty() && dead(HazardKill))
        out << HazardKill;
    return out;
}

void DeskRecord::hazardInput(Role role, quint64 k, quint32 universe, quint32 channel, uchar value)
{
    OutputRuleKeeper *keeper = m_doc != nullptr ? m_doc->outputRuleKeeper() : nullptr;
    if (keeper == nullptr)
        return;
    if (role == HazardKill)
    {
        // Always, as STOP: a learn, Identify or Assign to Control open too.
        if (value > 0)
        {
            keeper->killHazards();
            emit fired(tr("Hazards killed"));
        }
        return;
    }
    // A release always lets go: back to safe at once.
    if (value == 0)
    {
        m_down.remove(k);
        if (role == HazardHold)
            keeper->setHazardHold(false);
        return;
    }
    /* The device's dump after a replug is no press, and a control held
       across it counts only after a release then a press (as GO). */
    ControlMap *cm = m_doc->controlMap();
    if (cm != nullptr && cm->isTriggerDump(universe, channel, value, tr("this computer's %1").arg(roleName(role))))
    {
        m_down.insert(k);
        return;
    }
    if (m_down.contains(k))
        return;
    if (m_doc->inputOutputMap() != nullptr && m_doc->inputOutputMap()->assignListening())
        return;
    /* Let go already at the device, the main thread having been busy: this
       press is older than that let-go (heard next), so it holds nothing. */
    if (role == HazardHold && m_doc->inputOutputMap() != nullptr
        && m_doc->inputOutputMap()->hazardFastPath()->letGoAtDevice())
        return;
    m_down.insert(k);
    if (role == HazardHold)
        keeper->setHazardHold(true);
    else if (role == HazardLockout)
    {
        // Pressed again, off: every hazard is then left disarmed.
        const bool on = !keeper->hazardsLockedOut();
        keeper->setHazardLockout(on);
        emit fired(on ? tr("Hazards locked out") : tr("Hazard lockout off"));
    }
    else
    {
        keeper->armHazards();
        emit fired(tr("Hazards armed"));
    }
}

void DeskRecord::portChanged(quint32 universe, bool anyComesOnline)
{
    /* What was set on a board before this computer ever saw it is kept by its
       name alone; where a port has an address too (Linux), it follows. */
    if (const InputOutputMap *iom = m_doc != nullptr ? m_doc->inputOutputMap() : nullptr)
        for (quint32 u = 0; u < iom->universesCount(); ++u)
        {
            const QString id = identityOfUniverse(u);
            const int at = int(id.lastIndexOf(QLatin1Char('@')));
            if (at > 0 && (!m_jobs.isEmpty() || anySet()))
                moveIdentity(id.left(at), id);
        }
    const QString was = m_gmLiveKey;
    seedFor(universe, anyComesOnline);
    rebind();
    /* The Grand Master's port (re)opened, or it moved to another: the
       device may dump its fader where it sits (a parked 0 would black the
       stage out), so it waits out the dump and picks up. Another
       universe's port leaves it alone (a pad replugged mid-fade). */
    if (isLive(GrandMaster)
        && (m_gmLiveKey != was || (universe != kInvalid && universe == m_universes[GrandMaster])))
        rearmGrandMaster();
}

bool DeskRecord::isOnPassthrough(Role role) const
{
    InputOutputMap *iom = m_doc != nullptr ? m_doc->inputOutputMap() : nullptr;
    const Binding &b = m_bindings[role];
    if (iom == nullptr || !b.isSet() || state(role) != NotPatched)
        return false;
    for (quint32 u = 0; u < iom->universesCount(); ++u)
        if (iom->getUniversePassthrough(int(u)) && identityOfUniverse(u) == b.identity)
            return true;
    return false;
}

void DeskRecord::forgetPatchUndo()
{
    if (m_patchedUniverse == kInvalid && !m_patchAddedUniverse)
        return;
    m_patchedUniverse = kInvalid;
    m_patchAddedUniverse = false;
    m_patchedDevice.clear();
    emit changed();
}

void DeskRecord::forgetHeld(quint32 universe)
{
    // The device went away or came back: a press it held never lets go.
    for (const quint64 k : m_swallow.values())
        if (quint32(k >> 32) == universe)
            endSwallow(k);
    for (auto it = m_stopHold.begin(); it != m_stopHold.end(); ++it)
        if (quint32(it.key() >> 32) == universe)
            it->released = true;
    for (const quint64 k : m_down.values())
        if (quint32(k >> 32) == universe)
            m_down.remove(k);
    m_shiftDown.remove(universe);
    shiftLampOff(universe);
    for (const quint64 k : m_chordDown.keys())
        if (quint32(k >> 32) == universe)
            m_chordDown.remove(k);
    if (isLive(GrandMaster) && m_universes[GrandMaster] == universe)
    {
        m_gmTouched = false;
        m_gmHandValue = -1;     // where its fader is, it says again
    }
}

void DeskRecord::endSwallow(quint64 k)
{
    m_swallow.remove(k);
    m_swallowAt.remove(k);
    m_swallowSeen.remove(k);
}

void DeskRecord::notifyGrandMasterWaiting()
{
    if (grandMasterWaiting() != m_gmWasWaiting)
    {
        m_gmWasWaiting = grandMasterWaiting();
        emit grandMasterWaitingChanged(m_gmWasWaiting);
    }
}

void DeskRecord::setLearning(bool on)
{
    m_learning = on;
    /* A press heard by a learn is not a press of anything else: no show
       listener (a Virtual Console widget, a trigger, a speed master) hears
       it while the desk listens, as the Control Map's own Learn fires
       nothing. Releases still go through, so nothing held is left on. */
    if (InputOutputMap *iom = m_doc != nullptr ? m_doc->inputOutputMap() : nullptr)
        iom->setDeskLearning(on);
}

void DeskRecord::applyStatic()
{
    InputOutputMap *iom = m_doc != nullptr ? m_doc->inputOutputMap() : nullptr;
    if (iom == nullptr)
        return;
    QSet<quint64> controls;
    for (Role r : roles())
        if (state(r) == Live)
            controls.insert(controlKey(m_universes[r], m_bindings[r].channel));
    // The console jobs too (Q431): no show listener hears them -- one press, one action.
    for (auto it = m_liveJobs.constBegin(); it != m_liveJobs.constEnd(); ++it)
        controls.insert(it.key());
    iom->setStaticControls(controls);
    // Q314: the show's own Grand Master input is a fallback, armed only while this has none.
    iom->setDeskGrandMaster(state(GrandMaster) == Live);
}

QString DeskRecord::duplicateWarning() const
{
    QStringList lines;
    QSet<QString> said;
    for (Role r : roles())
    {
        const Binding &b = m_bindings[r];
        if (!b.isSet() || said.contains(b.identity))
            continue;
        if (linesOf(b.identity).count() > 1)
        {
            said.insert(b.identity);
            lines << tr("Two devices are called %1: this computer's desk can't tell them apart, so it "
                        "uses the first one patched. Unplug one, or plug it into another port.").arg(b.device);
        }
    }
    return lines.join(QLatin1Char('\n'));
}

QStringList DeskRecord::seededDevices() const
{
    QStringList out = QSettings().value(settingsGroup() + QLatin1Char('/') + kSeeded).toStringList();
    // An entry an earlier build seeded for a patch with no device on its line.
    out.removeAll(QStringLiteral("midi:None"));
    return out;
}

QStringList DeskRecord::deferredRoles() const
{
    return QSettings().value(settingsGroup() + QLatin1Char('/') + kDeferred).toStringList();
}

bool DeskRecord::seedDefaults()
{
    return seedFor(kInvalid, true);
}

bool DeskRecord::seedFor(quint32 cutOverOn, bool cutOverAll)
{
    InputOutputMap *iom = m_doc != nullptr ? m_doc->inputOutputMap() : nullptr;
    if (iom == nullptr)
        return false;
    /* The show's PIN guards what a person changes on this desk (Q319). A board
       setting itself up is nobody's change: with a PIN it had no GO, no STOP
       and no Grand Master, and nothing said so. Never a hazard's hold, arm or
       kill key. */
    const bool locked = isLocked();
    QStringList seeded = seededDevices();
    QStringList deferred = deferredRoles();
    QStringList seededJobs = QSettings().value(settingsGroup() + QLatin1Char('/') + kSeededJobs).toStringList();
    const int jobsBefore = seededJobs.size();
    bool marked = false;
    bool learnedAny = false;
    bool jobsAny = false;
    for (quint32 u = 0; u < iom->universesCount(); ++u)
    {
        InputPatch *ip = iom->inputPatch(u);
        if (ip == nullptr || ip->plugin() == nullptr)
            continue;
        const SurfaceLayout layout = SurfaceLayout::forProfile(ip->profileName());
        /* The type's roles and console keys: one source, its input profile
           (board Q435 A). A drawn board's are its shipped type's (the layout
           takes them, SurfaceLayout::takeTypeRoles()); a board with no
           drawing (the APC mini, a fader box) has its profile's. */
        /* A board with no drawing is never set up by itself: its type's
           roles are offered by its Set Up (offeredTypeRoles()). */
        if (!layout.isValid())
            continue;
        const QList<SurfaceLayout::Role> typeRoles = layout.roles();
        const QList<SurfaceLayout::Role> consoleRoles = layout.consoleRoles();
        if (typeRoles.isEmpty() && consoleRoles.isEmpty())
            continue;
        const QString id = identityOfUniverse(u);
        if (id.isEmpty())
            continue;
        const QString boardName = layout.shortName();
        /* An earlier build seeded the APC mini mk2's STOP on its bare Shift key.
           Shift is Shift now and the stop is guarded (Shift + Scene 8): a STOP
           found on the board's Shift moves to the layout's STOP. */
        if (layout.isValid() && !locked)
        {
            Binding &stop = m_bindings[Stop];
            const quint32 to = layout.roleChannel(QStringLiteral("stop"));
            if (stop.isSet() && stop.identity == id && layout.shiftChannel() != kInvalid
                && stop.channel == layout.shiftChannel() && to != kInvalid && to != stop.channel)
            {
                // As seeding: never onto a control another role or the show uses.
                bool taken = false;
                for (Role r : roles())
                    if (r != Stop && m_bindings[r].isSet() && m_bindings[r].identity == id && m_bindings[r].channel == to)
                        taken = true;
                const ControlMap *cmap = m_doc->controlMap();
                if (!taken && !(cmap != nullptr && !cmap->bindingsOn(u, to).isEmpty()))
                {
                    stop.channel = to;
                    stop.control = controlName(u, to);
                    if (m_seededBinding.contains(int(Stop)))
                        m_seededBinding.insert(int(Stop), stop);
                    m_lastUniverses[Stop] = kInvalid;
                    learnedAny = true;
                    const QString say = tr("%1: the STOP was on the Shift key and is on %2 now (%3).")
                                            .arg(layout.shortName(), stop.control, layout.guardedStopWords());
                    if (SurfaceSetup *ss = m_doc->surfaceSetup())
                        ss->boardLog()->note(u, say);
                    emit refused(say);
                }
                else
                {
                    // Scene 8 is in use: the board has no stop until one is learned.
                    const QString say = stopNeedsRelearning(u, layout);
                    if (SurfaceSetup *ss = m_doc->surfaceSetup())
                        ss->boardLog()->note(u, say);
                    emit refused(say);
                }
            }
        }
        const bool seen = seeded.contains(id);
        if (!seen)
        {
            seeded << id;
            marked = true;
        }
        const bool mayCut = cutOverAll || u == cutOverOn;
        CutOver cut;
        for (const SurfaceLayout::Role &lr : std::as_const(typeRoles))
        {
            if (!lr.seed)
                continue;
            Role role = Stop;
            bool known = false;
            for (Role r : roles())
                if (roleKey(r) == lr.role)
                {
                    role = r;
                    known = true;
                }
            if (!known)
                continue;
            const QString dk = id + QLatin1Char('|') + roleKey(role);
            if (locked && isHazardRole(role))
                continue;       // no shipped board has one: a person's to give
            const bool held = m_bindings[role].isSet();
            bool cutting = false;
            if (held)
            {
                if (m_bindings[role].identity == id)
                    continue;
                /* Another board's: it keeps it while it is here. Gone, and
                   this one just came online: it hands the role over. */
                if (state(role) != NotConnected || !mayCut
                    || m_cutRefused.contains(id + QLatin1Char('|') + m_bindings[role].identity))
                {
                    if (!deferred.contains(dk))
                        deferred << dk;
                    marked = true;
                    continue;
                }
                cutting = true;
            }
            // A cleared default stays cleared, unless it waited for the board that held it.
            else if (seen && !deferred.contains(dk))
                continue;
            bool taken = false;
            for (Role r : roles())
                if (m_bindings[r].isSet() && m_bindings[r].identity == id && m_bindings[r].channel == lr.channel)
                    taken = true;
            /* A control the open show already uses is left to it: the desk
               would win on it (Q309) and silently block the show's trigger
               (the show's stop included, Q315). The role stays free to learn. */
            ControlMap *cm = m_doc->controlMap();
            // As is one given a job on the drawing before the board was first plugged in.
            const HitButtons *hits = m_doc->hitButtons();
            taken = taken || (!seen && (jobIndex(id, lr.channel) >= 0
                                        || (hits != nullptr && hits->job(ip->profileName(), lr.channel) != HitButtons::Nothing)));
            if (taken || (cm != nullptr && !cm->bindingsOn(u, lr.channel).isEmpty()))
                continue;
            Binding b;
            b.identity = id;
            b.plugin = ip->plugin()->name();
            b.device = ControllerJobs::midiModelName(ip->inputName());
            b.channel = lr.channel;
            b.control = controlName(u, lr.channel);
            b.on = true;
            if (cutting)
            {
                cut.roles << role;
                cut.was << m_bindings[role];
            }
            m_bindings[role] = b;
            if (cutting && m_seededBinding.contains(int(role)))
                m_below[int(role)].append({ m_seededBinding.value(int(role)), m_seededWas.value(int(role)) });
            else
                m_below.remove(int(role));
            m_seededBinding.insert(int(role), b);
            if (cutting)
                m_seededWas.insert(int(role), cut.was.last());
            else
                m_seededWas.remove(int(role));
            m_lastUniverses[role] = kInvalid;
            if (locked)
                m_seededLocked.insert(id);
            if (deferred.removeAll(dk) > 0)
                marked = true;
            learnedAny = true;
        }
        if (!cut.roles.isEmpty())
        {
            QStringList names;
            for (Role r : std::as_const(cut.roles))
                names << roleName(r);
            QString list = names.value(0);
            if (names.size() > 1)
                list = names.mid(0, names.size() - 1).join(QStringLiteral(", ")) + tr(" and ") + names.last();
            const QString from = cut.was.first().device;
            cut.newIdentity = id;
            cut.text = tr("%1 moved to %2 from %3.").arg(list, boardName, from);
            m_cut = cut;
        }
        // Its console keys (Q431), once per board: this computer's, in every show.
        if (seedJobsFor(u, id, consoleRoles, &seededJobs))
            jobsAny = true;
    }
    if (learnedAny || jobsAny)
        save();
    if (marked)
    {
        QSettings().setValue(settingsGroup() + QLatin1Char('/') + kSeeded, seeded);
        QSettings().setValue(settingsGroup() + QLatin1Char('/') + kDeferred, deferred);
    }
    if (seededJobs.size() != jobsBefore)
        QSettings().setValue(settingsGroup() + QLatin1Char('/') + kSeededJobs, seededJobs);
    if (jobsAny && !learnedAny)
    {
        rebind();
        emit changed();
    }
    if (learnedAny)
    {
        rebind();
        emit changed();
        if (!m_cut.text.isEmpty() && m_cut.roles.size() > 0 && m_cutAnnounced != m_cut.text + m_cut.newIdentity)
        {
            m_cutAnnounced = m_cut.text + m_cut.newIdentity;
            emit cutOver(m_cut.text);
        }
    }
    return learnedAny;
}

bool DeskRecord::releaseSeeded(const QString &identity)
{
    // What the board gave itself while the desk was locked, its Undo may take back.
    if (identity.isEmpty() || (isLocked() && !m_seededLocked.contains(identity)))
        return false;
    bool any = false;
    for (int r = 0; r < RoleCount; ++r)
    {
        const auto it = m_seededBinding.constFind(r);
        if (it == m_seededBinding.constEnd())
            continue;
        if (it->identity == identity)
        {
            // The top claim: what it took over goes back (to the claim under it, or the original).
            if (m_bindings[r] == *it)
            {
                const Binding was = m_seededWas.value(r);
                if (was.isSet())
                    m_cutRefused.insert(identity + QLatin1Char('|') + was.identity);
                m_bindings[r] = was;
                m_lastUniverses[r] = kInvalid;
                any = true;
            }
            QList<Claim> &below = m_below[r];
            if (below.isEmpty())
            {
                m_seededBinding.remove(r);
                m_seededWas.remove(r);
            }
            else
            {
                m_seededBinding.insert(r, below.last().seeded);
                m_seededWas.insert(r, below.last().was);
                below.removeLast();
            }
            continue;
        }
        // A claim under the top: taken out, the claim above it takes over what it had replaced.
        QList<Claim> &below = m_below[r];
        for (int i = below.size() - 1; i >= 0; --i)
            if (below.at(i).seeded.identity == identity)
            {
                const Binding was = below.at(i).was;
                if (i + 1 < below.size())
                    below[i + 1].was = was;
                else
                    m_seededWas.insert(r, was);
                below.removeAt(i);
                break;
            }
    }
    if (m_cut.newIdentity == identity)
        m_cut = CutOver();
    if (m_cutAnnounced.endsWith(identity))
        m_cutAnnounced.clear();     // its next cut-over is announced again
    QStringList seeded = seededDevices();
    if (seeded.removeAll(identity) > 0)
        QSettings().setValue(settingsGroup() + QLatin1Char('/') + kSeeded, seeded);
    // The roles it was waiting for from another board go with it.
    QStringList deferred = deferredRoles();
    const QString prefix = identity + QLatin1Char('|');
    const int before = deferred.size();
    for (int i = deferred.size() - 1; i >= 0; --i)
        if (deferred.at(i).startsWith(prefix))
            deferred.removeAt(i);
    if (deferred.size() != before)
        QSettings().setValue(settingsGroup() + QLatin1Char('/') + kDeferred, deferred);
    if (any)
    {
        save();
        rebind();
        emit changed();
    }
    return any;
}

bool DeskRecord::undoCutOver()
{
    if (m_cut.roles.isEmpty() || (isLocked() && !m_seededLocked.contains(m_cut.newIdentity)))
        return false;
    for (int i = 0; i < m_cut.roles.size(); ++i)
    {
        const Role r = m_cut.roles.at(i);
        if (m_bindings[r].identity == m_cut.newIdentity)
        {
            m_cutRefused.insert(m_cut.newIdentity + QLatin1Char('|') + m_cut.was.at(i).identity);
            m_bindings[r] = m_cut.was.at(i);
            m_lastUniverses[r] = kInvalid;
        }
    }
    m_cut = CutOver();
    m_cutAnnounced.clear();
    save();
    rebind();
    emit changed();
    return true;
}

QStringList DeskRecord::missingDevices() const
{
    QStringList out;
    for (Role r : roles())
        if (state(r) == NotPatched && !isOnPassthrough(r) && !out.contains(m_bindings[r].device))
            out << m_bindings[r].device;
    return out;
}

quint32 DeskRecord::patchIt(QString *what)
{
    InputOutputMap *iom = m_doc != nullptr ? m_doc->inputOutputMap() : nullptr;
    if (iom == nullptr)
        return kInvalid;
    for (Role r : roles())
    {
        if (state(r) != NotPatched || isOnPassthrough(r))
            continue;
        const QList<QPair<QLCIOPlugin *, quint32>> lines = linesOf(m_bindings[r].identity);
        if (lines.isEmpty())
            continue;
        /* A universe whose input is free: no patch, no controller slot,
           nothing kept offline, and no passthrough (it would send the desk's
           presses to DMX, and the desk would never hear them). */
        quint32 target = kInvalid;
        const QList<Universe *> unis = iom->universes();
        for (int u = 0; u < unis.size() && target == kInvalid; ++u)
        {
            Universe *uni = unis.at(u);
            if (uni->inputPatch() != nullptr || uni->hasInputSlot() || uni->passthrough())
                continue;
            bool kept = false;
            for (const Universe::OfflinePatch &p : uni->offlinePatches())
                kept = kept || p.tag == Universe::InputPatchTag;
            if (!kept)
                target = quint32(u);
        }
        bool added = false;
        if (target == kInvalid)
        {
            if (!iom->addUniverse())
                return kInvalid;
            target = iom->universesCount() - 1;
            added = true;
        }
        const QPair<QLCIOPlugin *, quint32> line = lines.first();
        if (!iom->setInputPatch(target, line.first->name(), line.first->inputs().value(int(line.second)),
                                line.second))
        {
            if (added)
                iom->removeUniverse(int(target));
            return kInvalid;
        }
        m_patchedUniverse = target;
        m_patchAddedUniverse = added;
        m_patchedDevice = m_bindings[r].device;
        m_doc->setModified();
        rebind();
        QString uni = iom->getUniverseNameByIndex(int(target));
        if (uni.isEmpty())
            uni = tr("Universe %1").arg(target + 1);
        if (what != nullptr)
            *what = tr("Patched %1 to %2's input.").arg(m_patchedDevice, uni);
        emit changed();
        return target;
    }
    return kInvalid;
}

bool DeskRecord::undoPatchIt(QString *what)
{
    InputOutputMap *iom = m_doc != nullptr ? m_doc->inputOutputMap() : nullptr;
    if (iom == nullptr || m_patchedUniverse == kInvalid || m_patchedUniverse >= iom->universesCount())
    {
        m_patchedUniverse = kInvalid;
        return false;
    }
    const quint32 u = m_patchedUniverse;
    iom->setInputPatch(u, KInputNone, QString(), QLCIOPlugin::invalidLine());
    if (m_patchAddedUniverse && u == iom->universesCount() - 1)
        iom->removeUniverse(int(u));
    if (what != nullptr)
        *what = tr("Took %1 off the show's patch again.").arg(m_patchedDevice);
    m_patchedUniverse = kInvalid;
    m_patchAddedUniverse = false;
    m_doc->setModified();
    rebind();
    emit changed();
    return true;
}

/*****************************************************************************
 * GO, and the Grand Master's pick-up
 *****************************************************************************/

QString DeskRecord::goTargetText() const
{
    ControlMap *cm = m_doc != nullptr ? m_doc->controlMap() : nullptr;
    ShowTreeController *st = m_doc != nullptr ? m_doc->showTree() : nullptr;
    const ShowTree::CueList *list = cm != nullptr && st != nullptr ? st->cueList(cm->runList()) : nullptr;
    if (list == nullptr)
        return tr("GO: the Run tab has no cue list");
    return tr("GO → %1").arg(list->name);
}

QString DeskRecord::grandMasterHint() const
{
    if (!grandMasterWaiting() || m_doc == nullptr || m_doc->inputOutputMap() == nullptr)
        return QString();
    const int current = m_doc->inputOutputMap()->grandMasterValue();
    const int percent = qRound(current * 100.0 / 255.0);
    return tr("GM waiting: bring the fader to %1 %").arg(percent);
}

void DeskRecord::rearmGrandMaster()
{
    m_gmPickup.rearm(now());
    notifyGrandMasterWaiting();
    // A motor fader is sent to the master: it is picked up when it arrives.
    sendGrandMasterToMotor(true);
    sendMotorAgainLater();
}

void DeskRecord::sendMotorAgainLater()
{
    /* Bench 9 (build 5414): the FaderPort plugged in, or replugged, went to
       the top and stayed there with the master at 50 %: a board that has
       just powered up moves its own fader and drops what it is sent
       meanwhile. Once it has settled it is sent the master again (never
       while a hand is on it: sendGrandMasterToMotor() checks). */
    if (m_motorAgain == nullptr)
    {
        m_motorAgain = new QTimer(this);
        m_motorAgain->setSingleShot(true);
        connect(m_motorAgain, &QTimer::timeout, this, [this]() {
            if (!isLive(GrandMaster))
                return;
            InputOutputMap *iom = m_doc != nullptr ? m_doc->inputOutputMap() : nullptr;
            const quint32 u = m_universes[GrandMaster];
            if (iom == nullptr || iom->faderFact(u, m_bindings[GrandMaster].channel) != FaderFact::Motorised)
                return;
            const quint32 ch = m_bindings[GrandMaster].channel;
            bool sent = false;
            const QMetaObject::Connection c = connect(iom, &InputOutputMap::feedbackSent, this,
                                                      [&sent, u, ch](quint32 uu, quint32 cc, uchar, const QVariant &) {
                                                          if (uu == u && cc == ch)
                                                              sent = true;
                                                      });
            sendGrandMasterToMotor(true);
            disconnect(c);
            if (SurfaceSetup *ss = m_doc->surfaceSetup())
                ss->boardLog()->note(u, sent ? tr("Motor sent again, the board settled")
                                             : grandMasterHandOn() ? tr("Motor not sent again: a hand is on the fader")
                                                           : tr("Motor not sent again (no feedback line, or the fader is moving)"));
        });
    }
    m_motorAgain->start(m_motorAgainMs);
}

void DeskRecord::sendGrandMasterToMotor(bool parks)
{
    if (m_gmFromFader || m_doc == nullptr || !isLive(GrandMaster))
        return;
    /* A hand on it, or about to let go: handReleased() sends it (what is
       held back here is pending, so a touch-off with no move still sends). */
    if (m_gmTouched || (m_gmSettle != nullptr && m_gmSettle->isActive()))
    {
        m_gmPending = true;
        return;
    }
    m_gmMoved = false;
    m_gmPending = false;
    InputOutputMap *iom = m_doc->inputOutputMap();
    if (iom == nullptr)
        return;
    const quint32 universe = m_universes[GrandMaster];
    const quint32 channel = m_bindings[GrandMaster].channel;
    /* A motor fader is driven to the master; a touch strip shows it as its
       lit dot (the pick-up's target). */
    const bool motor = iom->faderFact(universe, channel) == FaderFact::Motorised;
    if (!motor && !touchStripGrandMaster())
        return;
    const int gm = iom->grandMasterValue();
    if (SurfaceSetup *ss = m_doc->surfaceSetup())
        ss->boardLog()->note(universe, tr("Motor fader sent to the Grand Master, %1 % (%2)")
                                           .arg(qRound(gm * 100.0 / 255.0)).arg(gm));
    /* Parked on a board with a touch sensor (the FaderPort 2): the hand's
       next value, near the master, picks up from where the motor put it.
       A sent message is no proof the fader moved (a closed line, the
       P1-M's master fader while its Master key is dark), so it is the
       hand's value that says so (GrandMasterPickup::motorAt()). A board
       with no touch sensor never: a hand resting on it is taken for gone
       after a moment, and the motor sent against it. A touch strip's dot
       is only a light. */
    const bool touchSensor = grandMasterHasTouch();
    if (iom->sendFeedBack(universe, channel, gm, QVariant()) && parks && motor && touchSensor
        && !touchStripGrandMaster())
        m_gmPickup.motorAt(gm);
}

bool DeskRecord::touchStripGrandMaster() const
{
    if (!isLive(GrandMaster))
        return false;
    const SurfaceLayout lay = layoutOf(m_universes[GrandMaster]);
    return lay.isValid() && lay.touchPicksUp()
           && lay.roleChannel(QStringLiteral("gm")) == m_bindings[GrandMaster].channel;
}

bool DeskRecord::isGmTouch(quint32 universe, quint32 channel) const
{
    /* Review S1: the touch of the fader the Grand Master is bound to. The
       layout's "gmTouch" (the P1-M's 112 and fader 8's 111) only while the
       master is on the layout's own GM fader; a master learned on another
       motor fader has that fader's touch ("touch"), if any. */
    if (!isLive(GrandMaster) || m_universes[GrandMaster] != universe || channel == kInvalid)
        return false;
    const SurfaceLayout lay = layoutOf(universe);
    if (!lay.isValid())
        return false;
    const quint32 bound = m_bindings[GrandMaster].channel;
    if (lay.roleChannel(QStringLiteral("gm")) == bound && lay.isGmTouch(channel))
        return true;
    return lay.touchOf(bound) == channel;
}

bool DeskRecord::grandMasterHasTouch() const
{
    if (!isLive(GrandMaster))
        return false;
    const SurfaceLayout lay = layoutOf(m_universes[GrandMaster]);
    if (!lay.isValid())
        return false;
    const quint32 bound = m_bindings[GrandMaster].channel;
    return (lay.roleChannel(QStringLiteral("gm")) == bound && lay.gmTouchChannel() != kInvalid)
           || lay.touchOf(bound) != kInvalid;
}

void DeskRecord::watchGrandMasterTouch()
{
    /* Review S2: a touch-off that never comes (a lost message, a sticky
       sensor) must not hold the motor for good: a touch with no fader
       value for m_gmTouchExpiryMs is let go of. */
    if (m_gmTouchWatch == nullptr)
    {
        m_gmTouchWatch = new QTimer(this);
        connect(m_gmTouchWatch, &QTimer::timeout, this, [this]() {
            if (!m_gmTouched)
            {
                m_gmTouchWatch->stop();
                return;
            }
            if (now() - m_gmTouchSeenAt < m_gmTouchExpiryMs)
                return;
            if (SurfaceSetup *ss = m_doc != nullptr ? m_doc->surfaceSetup() : nullptr)
                ss->boardLog()->note(m_universes[GrandMaster],
                                     tr("Grand Master touch held %1 s with no move: taken as let go")
                                         .arg(m_gmTouchExpiryMs / 1000.0, 0, 'f', 1));
            handReleased();
        });
    }
    m_gmTouchWatch->start(qMax(50, m_gmTouchExpiryMs / 5));
}

SurfaceLayout DeskRecord::layoutOf(quint32 universe) const
{
    InputOutputMap *iom = m_doc != nullptr ? m_doc->inputOutputMap() : nullptr;
    const QString profile = iom != nullptr ? iom->boardProfileName(universe) : QString();
    return profile.isEmpty() ? SurfaceLayout() : SurfaceLayout::forProfile(profile);
}

QString DeskRecord::guardedWords(quint32 universe, quint32 channel, const QString &role) const
{
    const SurfaceLayout l = layoutOf(universe);
    const QString words = role == QLatin1String("stop") ? l.guardedStopWords() : l.guardedReleaseWords();
    if (words.isEmpty())
        return QString();
    // The layout's words name its seeded pads; a relearned STOP or GO is named itself.
    // A chord's words are the chord's, whatever key was pressed alone.
    if (l.roleChannel(role) == channel || (role == QLatin1String("stop") && !l.stopChord().isEmpty())
        || channel == l.shiftChannel())
        return words;
    return tr("%1 + %2").arg(controlName(universe, l.shiftChannel()), controlName(universe, channel));
}

bool DeskRecord::chordInput(quint32 universe, quint32 channel, uchar value)
{
    if (universe == ControlMap::KeyboardUniverse || m_doc == nullptr)
        return false;
    const SurfaceLayout lay = layoutOf(universe);
    const QList<quint32> &chord = lay.stopChord();
    if (chord.size() != 2 || !chord.contains(channel))
        return false;
    const quint64 k = controlKey(universe, channel);
    // One hold for the pair, whichever control came second.
    const quint64 ck = controlKey(universe, chord.first());
    if (value == 0)
    {
        if (m_chordDown.remove(k) > 0)
            m_chordUpAt.insert(universe, now());    // the hand leaving the chord (chordHandOn())
        auto h = m_stopHold.find(ck);
        if (h != m_stopHold.end())
            h->released = true;
        return false;
    }
    if (m_chordDown.contains(k) && now() - m_chordDown.value(k) <= kChordHoldMs)
        return false;                   // the same press heard again
    m_chordDown.insert(k, now());
    if (!chordPartnerDown(universe, channel))
        return false;
    /* Both down, but the other key went down too long ago (a slow hand, or a
       release that was lost): no stop, and said so -- the keys' own jobs do
       nothing either (chordPartnerDown()). */
    if (!chordPartnerHeld(universe, channel))
    {
        const QString words = guardedWords(universe, channel, QStringLiteral("stop"));
        const QString say = tr("%1: press %2 together to stop.")
                                .arg(lay.shortName(), QString(words).replace(QStringLiteral(" + "), tr(" and ")));
        if (SurfaceSetup *ss = m_doc->surfaceSetup())
            ss->boardLog()->note(universe, tr("STOP refused: the chord's other key went down over %1 s ago")
                                               .arg(kChordHoldMs / 1000));
        refusedOverStop(say);
        return false;
    }
    if (SurfaceSetup *ss = m_doc->surfaceSetup())
        ss->boardLog()->note(universe, tr("STOP: both chord keys are down, the desk stops"));
    stopPressed(ck, value);
    m_chordStopAt.insert(universe, now());
    /* How it is let go, said at once (bench 9.11, the P1-M: its SHIFT is a
       touchscreen panel, not always up). A chord board's release is one
       press of its GO unless its map asks for Shift. */
    if (!shiftGuardsRelease(universe) && isLive(Go) && m_universes[Go] == universe
        && m_doc->outputRuleKeeper() != nullptr && m_doc->outputRuleKeeper()->emergencyStopped())
        emit said(tr("%1: stopped. %2 releases the stop.")
                       .arg(lay.shortName(), controlName(universe, m_bindings[Go].channel).toUpper()));
    return true;
}

bool DeskRecord::chordHandOn(quint32 universe) const
{
    /* A chord key still down (one gone longer than kChordHoldMs is a lost
       release, never a hand), or the stop or the hand's leaving the chord
       less than kChordReleaseMs ago. */
    for (auto it = m_chordDown.constBegin(); it != m_chordDown.constEnd(); ++it)
        if (quint32(it.key() >> 32) == universe && now() - it.value() <= kChordHoldMs)
            return true;
    for (const QHash<quint32, qint64> *at : { &m_chordStopAt, &m_chordUpAt })
        if (at->contains(universe) && now() - at->value(universe) < kChordReleaseMs)
            return true;
    return false;
}

bool DeskRecord::chordPartnerHeld(quint32 universe, quint32 channel) const
{
    const QList<quint32> chord = layoutOf(universe).stopChord();
    if (chord.size() != 2 || !chord.contains(channel))
        return false;
    const auto it = m_chordDown.constFind(controlKey(universe, chord.first() == channel ? chord.last() : chord.first()));
    return it != m_chordDown.constEnd() && now() - it.value() <= kChordHoldMs;
}

quint32 DeskRecord::chordPartnerOf(quint32 universe, quint32 channel) const
{
    if (!isChordKey(universe, channel))
        return kInvalid;
    const QList<quint32> chord = layoutOf(universe).stopChord();
    return chord.first() == channel ? chord.last() : chord.first();
}

bool DeskRecord::chordPartnerDown(quint32 universe, quint32 channel) const
{
    const quint32 partner = chordPartnerOf(universe, channel);
    return partner != kInvalid && m_chordDown.contains(controlKey(universe, partner));
}

bool DeskRecord::isChordKey(quint32 universe, quint32 channel) const
{
    if (universe == ControlMap::KeyboardUniverse)
        return false;
    const QList<quint32> chord = layoutOf(universe).stopChord();
    return chord.size() == 2 && chord.contains(channel);
}

bool DeskRecord::chordGuardsStop(quint32 universe, quint32 channel) const
{
    Q_UNUSED(channel)
    // On a board with a stop chord, a STOP on any key is refused alone, a learned one too.
    return !layoutOf(universe).stopChord().isEmpty();
}

QString DeskRecord::stopNeedsRelearning(quint32 universe, const SurfaceLayout &layout) const
{
    Q_UNUSED(universe)
    return tr("%1: %2 is in use -- learn STOP on another key in Control ▸ Control Surfaces… ▸ All Surfaces ▸ GO, STOP and Hazards")
        .arg(layout.shortName(), controlName(universe, layout.roleChannel(QStringLiteral("stop"))));
}

QString DeskRecord::stopWords(quint32 universe) const
{
    const QString words = layoutOf(universe).guardedStopWords();
    return words.isEmpty() ? tr("Shift + STOP") : words;
}

bool DeskRecord::chordBoardPatched() const
{
    InputOutputMap *iom = m_doc != nullptr ? m_doc->inputOutputMap() : nullptr;
    if (iom == nullptr)
        return false;
    for (quint32 u = 0; u < iom->universesCount(); ++u)
        if (isBoardHere(u) && !layoutOf(u).stopChord().isEmpty())
            return true;
    return false;
}

bool DeskRecord::hasShift(quint32 universe) const
{
    return layoutOf(universe).shiftChannel() != kInvalid;
}

bool DeskRecord::shiftGuardsStop(quint32 universe) const
{
    const SurfaceLayout l = layoutOf(universe);
    if (l.shiftChannel() == kInvalid)
        return false;
    const ControlMap *cm = m_doc->controlMap();
    const int set = cm != nullptr ? cm->shiftGuardStopSetting(l.profileName()) : int(ControlMap::GuardAuto);
    return set == ControlMap::GuardAuto ? l.shiftGuardsStop() : set == ControlMap::GuardOn;
}

QStringList DeskRecord::unguardedStops() const
{
    QStringList out;
    QSet<QString> said;
    InputOutputMap *iom = m_doc->inputOutputMap();
    for (quint32 u = 0; u < iom->universesCount(); ++u)
    {
        InputPatch *ip = iom->inputPatch(u);
        if (ip == nullptr || ip->plugin() == nullptr)
            continue;
        const SurfaceLayout l = layoutOf(u);
        if (!l.shiftGuardsStop() || shiftGuardsStop(u) || said.contains(l.profileName()))
            continue;
        said.insert(l.profileName());
        out << tr("%1: STOP is one key. Connections ▸ Devices ▸ %1 ▸ Stop needs Shift").arg(l.shortName());
    }
    return out;
}

bool DeskRecord::shiftGuardsRelease(quint32 universe) const
{
    const SurfaceLayout l = layoutOf(universe);
    if (l.shiftChannel() == kInvalid)
        return false;
    const ControlMap *cm = m_doc->controlMap();
    const int set = cm != nullptr ? cm->shiftGuardReleaseSetting() : int(ControlMap::GuardAuto);
    return set == ControlMap::GuardAuto ? l.shiftGuardsRelease() : set == ControlMap::GuardOn;
}

bool DeskRecord::grandMasterHandOn() const
{
    return m_gmTouched || (m_gmSettle != nullptr && m_gmSettle->isActive());
}

void DeskRecord::handSettled(quint64 gen)
{
    // A value came after the timer ran out (queued behind it): still moving.
    if (gen != m_gmHandGen || m_gmTouched || (m_gmSettle != nullptr && m_gmSettle->isActive()))
        return;
    handReleased(false);
}

void DeskRecord::handReleased(bool touchOff)
{
    if (m_gmSettle != nullptr)
        m_gmSettle->stop();
    m_gmTouched = false;
    if (m_gmTouchWatch != nullptr)
        m_gmTouchWatch->stop();
    if (!m_gmMoved && !m_gmPending)
        return;
    /* On a board with a touch sensor a settle (no touch-off heard) never
       sends the fader its own value: it is there already, the hand may be
       moving it on (a pause in a slow move; values still on their way),
       and its touch-off -- what makes such a board drive back to the last
       place it was sent -- sends it. Only a master that is not where the
       hand left it (moved from elsewhere meanwhile, or a move still
       waiting to pick up) is sent. A board with no touch sensor keeps the
       hold-off: it is sent the master once the hand has been still. */
    const bool touchSensor = grandMasterHasTouch();
    if (!touchOff && touchSensor && m_doc != nullptr && m_doc->inputOutputMap() != nullptr
        && m_gmHandValue >= 0 && int(m_doc->inputOutputMap()->grandMasterValue()) == m_gmHandValue)
    {
        m_gmMoved = false;
        m_gmPending = false;
        return;
    }
    /* The motor fader holds the last position the host sent it and drives
       back there when let go: send it where the master is now, so it stays
       (a hand that moved it is the master's value; a move still waiting to
       pick up is NOT echoed as taken: the master has not moved to it). */
    sendGrandMasterToMotor(true);
}

void DeskRecord::lampShift(quint32 universe, quint32 channel, bool down)
{
    if (!down)
    {
        shiftLampOff(universe);
        return;
    }
    InputOutputMap *iom = m_doc != nullptr ? m_doc->inputOutputMap() : nullptr;
    InputPatch *ip = iom != nullptr ? iom->inputPatch(universe) : nullptr;
    QLCInputProfile *profile = ip != nullptr ? ip->profile() : nullptr;
    QLCInputChannel *ich = profile != nullptr ? profile->channel(channel) : nullptr;
    // Only a board that lights nothing there itself, with a lamp in its profile.
    if (ich == nullptr || !layoutOf(universe).shiftLamp()
        || (ich->lowerValue() == 0 && ich->upperValue() == UCHAR_MAX))
        return;
    if (iom->sendFeedBack(universe, channel, ich->upperValue(), profile->channelExtraParams(ich)))
        m_shiftLit.insert(universe);
}

void DeskRecord::shiftLampOff(quint32 universe)
{
    /* Every way a Shift stops being held ends dark: its release, the board
       gone or back (forgetHeld()), the desk no longer listening (its roles
       cleared). Refused while a controller's setup holds the board's
       lights: tried again when it lets go (boardLampsReleased). */
    if (!m_shiftLit.contains(universe))
        return;
    InputOutputMap *iom = m_doc != nullptr ? m_doc->inputOutputMap() : nullptr;
    InputPatch *ip = iom != nullptr ? iom->inputPatch(universe) : nullptr;
    QLCInputProfile *profile = ip != nullptr ? ip->profile() : nullptr;
    const quint32 channel = layoutOf(universe).shiftChannel();
    QLCInputChannel *ich = profile != nullptr ? profile->channel(channel) : nullptr;
    if (ich == nullptr)
    {
        m_shiftLit.remove(universe);    // no board there now: nothing to light
        return;
    }
    if (iom->sendFeedBack(universe, channel, ich->lowerValue(), profile->channelExtraParams(ich)))
        m_shiftLit.remove(universe);
}

void DeskRecord::grandMaster(uchar value)
{
    /* Q316: while a show loads its ports open and dump (the app paints
       between items): none of it is a hand on the fader. Picked up after. */
    if (m_doc->loadStatus() == Doc::Loading)
        return;
    InputOutputMap *iom = m_doc->inputOutputMap();
    const int current = iom->grandMasterValue();
    /* A touch strip's value before its touch note (or with the note lost) is
       as unsafe as one after it: with no finger known to be down, every value
       picks up again. */
    if (!m_gmTouched && touchStripGrandMaster())
        m_gmPickup.touchBegan();
    m_gmHandValue = value;
    ++m_gmHandGen;
    m_gmTouchSeenAt = now();        // a touch with moves is a hand, not a stuck sensor
    const bool taken = m_gmPickup.accept(value, current, now());
    if (!taken && m_universes[GrandMaster] != kInvalid && now() - m_gmRefusedNoteAt > 1000)
        if (SurfaceSetup *ss = m_doc->surfaceSetup())
        {
            // The drive-back's why, on the bench: the move was not the master's.
            m_gmRefusedNoteAt = now();
            ss->boardLog()->note(m_universes[GrandMaster],
                                 tr("Fader at %1 not taken: the Grand Master (%2) waits for it to come "
                                    "to it (pick-up)").arg(value).arg(current));
        }
    if (taken && value != current)
    {
        // The fader's own move: never sent back to it (a motor would fight the hand)
        m_gmFromFader = true;
        iom->setGrandMasterValue(value);
        m_gmFromFader = false;
    }
    /* A hand moved the fader: when it lets go (touch off), or has not moved
       for a moment on a board with no touch sensor, the motor is sent the
       master, so it does not drive back to where the host last sent it. */
    m_gmMoved = true;
    if (!m_gmTouched)
    {
        if (m_gmSettle == nullptr)
        {
            m_gmSettle = new QTimer(this);
            m_gmSettle->setSingleShot(true);
            /* Settled: read once the input already queued is in (a busy
               GUI thread runs an overdue timer before it). */
            connect(m_gmSettle, &QTimer::timeout, this, [this]() {
                const quint64 gen = m_gmHandGen;
                QMetaObject::invokeMethod(this, [this, gen]() { handSettled(gen); }, Qt::QueuedConnection);
            });
        }
        m_gmSettle->start(m_gmSettleMs);
    }
    notifyGrandMasterWaiting();
}

bool DeskRecord::sayWrongMode(quint32 universe, quint32 channel, const SurfaceLayout &lay)
{
    if (!lay.wrongModeChannels().contains(channel) || now() - m_wrongModeSaidAt < kWrongModeAgainMs)
        return false;
    // Someone gave that control a job in this mode: their choice.
    const ControlMap *cm = m_doc != nullptr ? m_doc->controlMap() : nullptr;
    if (cm != nullptr && !cm->bindingsOn(universe, channel).isEmpty())
        return false;
    m_wrongModeSaidAt = now();
    if (SurfaceSetup *ss = m_doc->surfaceSetup())
        ss->boardLog()->note(universe, lay.wrongModeWords());
    emit refused(QStringLiteral("%1: %2").arg(lay.shortName(), lay.wrongModeWords()));
    return true;
}

bool DeskRecord::sayRoleElsewhere(quint32 universe, quint32 channel, uchar value, quint64 k)
{
    /* The virtual bench (2026-11-27): STOP and the Grand Master learned on
       the APC64, the FaderPort plugged in beside it -- its Shift+Stop and
       its fader did nothing, and nothing said why. One STOP and one Grand
       Master per computer stays the rule (the old board is here, so
       nothing moves); the board says where they are. */
    if (value == 0)
    {
        m_down.remove(k);
        bareStopIsDump(universe, channel, value);   // a release arms the next press (strict rule)
        return false;
    }
    if (m_down.contains(k))
        return false;
    const SurfaceLayout lay = layoutOf(universe);
    if (!lay.isValid())
        return false;
    if (sayWrongMode(universe, channel, lay))
        return false;
    for (const SurfaceLayout::Role &r : lay.roles())
    {
        Role role = Stop;
        if (r.role == roleKey(GrandMaster))
            role = GrandMaster;
        else if (r.role == roleKey(Go))
            role = Go;
        else if (r.role == roleKey(Back))
            role = Back;
        else if (r.role != roleKey(Stop))
            continue;
        if (r.channel != channel || !isSet(role) || universeOf(role) == universe)
            continue;
        if (role == Stop)
        {
            ControlMap *cm = m_doc->controlMap();
            /* A mixer board's STOP in its Timeline mode (the P1-M's FLIP) is
               the Timeline's, whoever has this computer's STOP (review B1). */
            if (cm != nullptr && cm->transport()->owns(universe, channel))
                return true;
            /* The chord's second press: chordInput() stopped (or said why
               not). Nothing more here (review S1). */
            if (chordGuardsStop(universe, channel) && chordPartnerDown(universe, channel))
            {
                m_down.insert(k);
                return true;
            }
        }
        /* Bench 9 (build 5414): Shift+Stop on the FaderPort with this
           computer's STOP on another board stopped nothing. A board's own
           STOP with its Shift held is two hands on purpose: it stops
           wherever the STOP role is (an extra ALL OFF beats a missed one).
           A STOP that is one key here still only says where STOP is. */
        if (role == Stop && !chordGuardsStop(universe, channel) && shiftGuardsStop(universe) && shiftHeld(universe)
            && channel != lay.shiftChannel())
        {
            m_down.insert(k);
            if (SurfaceSetup *ss = m_doc->surfaceSetup())
                ss->boardLog()->note(universe, tr("STOP with Shift held: stop (this computer's STOP is on %1)")
                                                   .arg(m_bindings[Stop].device.isEmpty() ? m_bindings[Stop].identity
                                                                                          : m_bindings[Stop].device));
            stopPressed(k, value);
            return true;
        }
        /* GO and Back (bench 053, the P1-M beside the FaderPort that has
           them): said too, unless the show gave the key a job of its own
           or the board's Timeline mode has it. */
        if (role == Go || role == Back)
        {
            ControlMap *cm = m_doc->controlMap();
            if (cm != nullptr && (!cm->bindingsOn(universe, channel).isEmpty()
                                  || cm->transport()->owns(universe, channel)))
                continue;
        }
        /* Q397 A: the board's printed STOP alone releases the running cue
           lists, wherever this computer's STOP is; with nothing running it
           says where STOP is. */
        if (role == Stop && (shiftGuardsStop(universe) || chordGuardsStop(universe, channel)))
        {
            m_down.insert(k);
            if (bareStopIsDump(universe, channel, value))
                return true;            // a replugged board's dump: no release, nothing said
            if (bareStop(universe, channel, chordGuardsStop(universe, channel), true))
                return true;
        }
        if (role == Stop || role == Go || role == Back)
            m_down.insert(k);       // once a press
        else if (now() - m_elsewhereSaidAt < 2000)
            return false;           // a fader: once in a while, not on every value
        m_elsewhereSaidAt = now();
        const QString where = m_bindings[role].device.isEmpty() ? m_bindings[role].identity
                                                                : m_bindings[role].device;
        if (SurfaceSetup *ss = m_doc->surfaceSetup())
            ss->boardLog()->note(universe, tr("%1 here does nothing: this computer's %1 is on %2")
                                               .arg(roleName(role), where));
        emit refused(tr("%1: this computer's %2 is on %3. Click it on this board's map to move it here.")
                         .arg(lay.shortName(), roleName(role), where));
        return true;
    }
    return false;
}

void DeskRecord::goPressed(bool back, bool toStart)
{
    ControlMap *cm = m_doc->controlMap();
    ShowTreeController *st = m_doc->showTree();
    const ShowTree::CueList *list = cm != nullptr && st != nullptr ? st->cueList(cm->runList()) : nullptr;
    if (list == nullptr || list->chaser == ShowTree::invalidId())
    {
        emit refused(tr("%1: the Run tab has no cue list.").arg(roleName(back ? Back : Go)));
        return;
    }
    ShowControl::Request r;
    r.chaser = list->chaser;
    r.command = toStart ? ShowControl::ToStart : back ? ShowControl::Back : ShowControl::Go;
    // The one run path, with its double-GO guard (Q317: one press, no arm).
    if (m_doc->showControl()->run(r, ShowControl::RouteControlMap))
        emit fired(toStart ? tr("%1: back to the beginning. GO plays its first cue.").arg(list->name)
                   : back ? tr("Back: %1").arg(list->name) : tr("GO %1").arg(list->name));
}

bool DeskRecord::bareStopIsDump(quint32 universe, quint32 channel, uchar value)
{
    ControlMap *cm = m_doc != nullptr ? m_doc->controlMap() : nullptr;
    return cm != nullptr && cm->isTriggerDump(universe, channel, value, tr("the board's STOP alone"));
}

int DeskRecord::releaseCueLists()
{
    ShowTreeController *st = m_doc != nullptr ? m_doc->showTree() : nullptr;
    ShowControl *sc = m_doc != nullptr ? m_doc->showControl() : nullptr;
    if (st == nullptr || sc == nullptr)
        return 0;
    QList<quint32> running;
    for (const ShowTree::Production &p : st->productions())
        for (const ShowTree::CueList &l : p.lists)
        {
            // A Looks section or a cue's sub-cues are not a cue list of their own (productionOfChaser()).
            if (l.looks || l.isSubCues())
                continue;
            Function *f = l.chaser != ShowTree::invalidId() ? m_doc->function(l.chaser) : nullptr;
            if (f != nullptr && f->isRunning() && !running.contains(l.chaser))
                running << l.chaser;
        }
    int released = 0;
    m_releaseHeld = 0;
    const QMetaObject::Connection heldConn = connect(sc, &ShowControl::commandHeld, this,
                                                     [this](const QString &, quint32, ShowControl::Route) { ++m_releaseHeld; });
    for (quint32 chaser : std::as_const(running))
    {
        /* The Run tab's Stop, the one run path: the list stops with its
           cues' fade out (a release), never ALL OFF or a Blackout. */
        ShowControl::Request r;
        r.command = ShowControl::Stop;
        r.chaser = chaser;
        if (sc->run(r, ShowControl::RouteControlMap))
            ++released;
    }
    disconnect(heldConn);
    return released;
}

bool DeskRecord::bareStop(quint32 universe, quint32 channel, bool chord, bool elsewhere)
{
    const SurfaceLayout lay = layoutOf(universe);
    const QString words = guardedWords(universe, channel, QStringLiteral("stop"));
    const int released = releaseCueLists();
    SurfaceSetup *ss = m_doc->surfaceSetup();
    if (released == 0 && m_releaseHeld > 0)
    {
        /* Running, but the double-GO guard held the Stop (a GO a moment
           ago): never "nothing running" (review S3). */
        if (ss != nullptr)
            ss->boardLog()->note(universe, tr("STOP alone: held by the double-GO guard"));
        refusedOverStop(tr("%1: STOP held by the double-GO guard. Press it again.").arg(lay.shortName()));
        return true;
    }
    if (released > 0)
    {
        if (ss != nullptr)
            ss->boardLog()->note(universe, tr("STOP alone: %n cue list(s) released (not the emergency stop)", "",
                                              released));
        answerAll(m_stopSaid);          // pressed again, as the last one asked
        refusedOverStop(tr("%1: cue list released. %2 stops everything.")
                            .arg(lay.shortName(), words.isEmpty() ? tr("Shift + STOP") : words));
        return true;
    }
    if (ss != nullptr)
        ss->boardLog()->note(universe, chord ? tr("STOP alone: nothing running to release (its chord key is not held)")
                                             : tr("STOP alone: nothing running to release (Shift is not held)"));
    // Nothing running: in Design it says nothing; elsewhere, where STOP is is said by the caller.
    if (elsewhere || m_doc->mode() != Doc::Operate)
        return false;
    refusedOverStop(words.isEmpty() ? tr("%1: Shift+Stop stops.").arg(lay.shortName())
                                    : tr("%1: %2 stops.").arg(lay.shortName(), words));
    return true;
}

void DeskRecord::refusedOverStop(const QString &why, bool release)
{
    QStringList &said = release ? m_releaseSaid : m_stopSaid;
    if (!said.contains(why))
        said << why;
    emit refused(why);
}

void DeskRecord::answerAll(QStringList &said)
{
    const QStringList done = said;
    said.clear();
    for (const QString &why : done)
        emit answered(why);
}

void DeskRecord::stopPressed(quint64 k, uchar value)
{
    Q_UNUSED(value);
    // A press after a release fires; a held press that resends, once a second.
    StopHold &h = m_stopHold[k];
    const bool fire = h.released || !h.lastFired.isValid() || h.lastFired.elapsed() >= 1000;
    h.released = false;
    if (!fire)
        return;
    if (m_doc->showControl()->allOff(ShowControl::RouteControlMap))
    {
        h.lastFired.start();
        emit fired(tr("ALL OFF"));
    }
}

/*****************************************************************************
 * What Show Review and the desk chip say of this computer
 *****************************************************************************/

QStringList DeskRecord::reviewLines() const
{
    QStringList out;
    // The spotter's roles: said when set, or when the show has a hazard.
    const OutputRuleKeeper *keeper = m_doc != nullptr ? m_doc->outputRuleKeeper() : nullptr;
    const bool hazards = keeper != nullptr && !keeper->hazards().isEmpty();
    for (Role r : roles())
    {
        if (isHazardRole(r) && !m_bindings[r].isSet() && !hazards)
            continue;
        QString text;
        switch (state(r))
        {
            case NotSet:
                text = r == Stop ? tr("not set: the show's own stop and the keyboard's are the stops")
                                 : tr("not set");
                break;
            case Live:
                text = tr("%1 · reachable now").arg(stateText(r));
                break;
            default:
                text = stateText(r);
                break;
        }
        out << tr("%1: %2").arg(roleName(r), text);
    }
    if (isLive(Go) || isLive(Back))
        out << goTargetText();
    // A board whose stop is a chord has it on whether or not a role is set.
    if (InputOutputMap *iom = m_doc != nullptr ? m_doc->inputOutputMap() : nullptr)
        for (quint32 u = 0; u < iom->universesCount(); ++u)
        {
            const SurfaceLayout lay = layoutOf(u);
            if (isBoardHere(u) && !lay.stopChord().isEmpty())
                out << tr("STOP chord: %1: %2, always on").arg(lay.shortName(), stopWords(u));
        }
    /* The console jobs (Q431), one line per board: "iCON P1-M: 8 console
       jobs, all live", or which are not and why. */
    for (const QString &id : jobBoards())
    {
        if (isSparePort(id))
            continue;
        const QList<Job> list = jobsOf(id);
        QStringList off;
        for (const Job &j : list)
            if (!isJobLive(j))
                off << tr("%1 %2 (%3)").arg(j.control, jobName(j.job), jobStateText(j));
        const QString device = list.first().device.isEmpty() ? id : list.first().device;
        const QString count = list.size() == 1 ? tr("1 console job") : tr("%1 console jobs").arg(list.size());
        if (off.isEmpty())
            out << tr("%1: %2, all live").arg(device, count);
        else if (off.size() == list.size() && linesOf(id).isEmpty())
            out << tr("%1: %2, the board is not connected").arg(device, count);
        else
            out << tr("%1: %2; not live: %3").arg(device, count, off.join(QStringLiteral("; ")));
    }
    const QString dup = duplicateWarning();
    if (!dup.isEmpty())
        out << dup.split(QLatin1Char('\n'));
    return out;
}

bool DeskRecord::isSparePort(const QString &identity) const
{
    InputOutputMap *iom = m_doc != nullptr ? m_doc->inputOutputMap() : nullptr;
    const QList<Job> list = jobsOf(identity);
    if (iom == nullptr || list.isEmpty())
        return false;
    const QString board = iom->profileOfOtherPort(list.first().device);
    if (board.isEmpty())
        return false;
    for (quint32 u = 0; u < iom->universesCount(); ++u)
        if (const InputPatch *ip = iom->inputPatch(u);
            ip != nullptr && identityOfUniverse(u) == identity && !ip->profileName().isEmpty()
            && ip->profileName() != board)
            return false;
    return true;
}

QList<DeskRecord::ReviewIssue> DeskRecord::reviewIssues() const
{
    QList<ReviewIssue> out;
    const QString andWord = tr(" and ");
    auto listOf = [&andWord](const QStringList &names) {
        return names.size() < 2 ? names.join(QString())
                                : names.mid(0, names.size() - 1).join(QStringLiteral(", ")) + andWord + names.last();
    };

    /* The roles that can't be reached, one line a cause: an APC unplugged
       takes GO, Back and STOP with it. The hazard keys are FIX-22's. */
    QStringList causes;
    QHash<QString, QStringList> dead;
    QHash<QString, Role> firstOf;
    for (Role r : roles())
    {
        const State st = state(r);
        if (isHazardRole(r) || (st != NotPatched && st != NotConnected))
            continue;
        const QString why = stateText(r);
        if (!dead.contains(why))
        {
            causes << why;
            firstOf.insert(why, r);
        }
        dead[why] << roleName(r);
    }
    for (const QString &why : std::as_const(causes))
    {
        const Role r = firstOf.value(why);
        const QString device = m_bindings[r].device;
        ReviewIssue i;
        i.warns = true;
        i.text = dead.value(why).size() == 1
            ? tr("%1 does nothing: %2.").arg(dead.value(why).first(), why)
            : tr("%1 do nothing: %2.").arg(listOf(dead.value(why)), why);
        i.howToFix = state(r) == NotConnected
            ? tr("Plug %1 in, or learn another control in GO, STOP and Hazards.").arg(device)
            : isOnPassthrough(r) ? tr("Turn passthrough off on its universe in Connections, or learn another control "
                                      "in GO, STOP and Hazards.")
                                 : tr("Patch %1 into this show in Connections, or learn another control in GO, STOP and Hazards.")
                                       .arg(device);
        i.jump = QStringLiteral("deskroles");
        out << i;
    }
    const QStringList twins = duplicateWarning().split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString &line : twins)
    {
        ReviewIssue i;
        i.warns = true;
        i.text = line;
        i.jump = QStringLiteral("deskroles");
        out << i;
    }

    // The console keys (Q431), one line a board, only where some do nothing.
    for (const QString &id : jobBoards())
    {
        if (isSparePort(id))
            continue;
        const QList<Job> list = jobsOf(id);
        const QString device = list.first().device.isEmpty() ? id : list.first().device;
        // Said not to be used on this computer: away is how it is meant to be.
        const bool notUsed = SurfaceAutoPatch::notUsedHere(device);
        const QString keys = list.size() == 1 ? tr("1 console key") : tr("%1 console keys").arg(list.size());
        QStringList off;
        bool away = false, unpatched = false;
        for (const Job &j : list)
        {
            const JobState st = jobState(j);
            away = away || st == JobNotConnected;
            unpatched = unpatched || st == JobNotPatched;
            if (st == JobOff || st == JobUnknown)
                off << tr("%1 %2 (%3)").arg(j.control, jobName(j.job), jobStateText(j));
        }
        ReviewIssue i;
        i.jump = QStringLiteral("board");
        i.data << id;
        if (away && notUsed)
            continue;
        if (away)
        {
            i.text = tr("%1 is not plugged in: its %2 on this computer do nothing.").arg(device, keys);
            i.howToFix = tr("Plug it in, or take its keys off this computer (Forget This Board, on its page).");
        }
        else if (unpatched)
        {
            i.text = tr("%1 is plugged in but not in this show: its %2 do nothing here.").arg(device, keys);
            i.howToFix = tr("Set it up in Control Surfaces, or leave it if this show doesn't use it.");
        }
        else if (!off.isEmpty())
        {
            i.text = tr("%1: %2.").arg(device, off.join(QStringLiteral("; ")));
            i.howToFix = tr("Give that key another job, or take the job off it, on the board's map.");
        }
        else
            continue;
        out << i;
    }
    return out;
}

bool DeskRecord::reviewNeedsAttention() const
{
    for (Role r : roles())
        if (state(r) == NotPatched || state(r) == NotConnected)
            return true;
    return !duplicateWarning().isEmpty();
}

/*****************************************************************************
 * Export / import
 *****************************************************************************/

bool DeskRecord::exportTo(const QString &path, QString *error) const
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
    {
        if (error != nullptr)
            *error = file.errorString();
        return false;
    }
    QXmlStreamWriter w(&file);
    w.setAutoFormatting(true);
    w.writeStartDocument();
    w.writeStartElement(kFileRoot);
    // Version 2 adds the console jobs (Q431); a version 1 reader skips them.
    w.writeAttribute(QStringLiteral("Version"), QString::number(kDeskFileVersion));
    for (Role r : roles())
    {
        const Binding &b = m_bindings[r];
        if (!b.isSet())
            continue;
        w.writeStartElement(QStringLiteral("Role"));
        w.writeAttribute(QStringLiteral("Key"), roleKey(r));
        w.writeAttribute(QStringLiteral("Identity"), b.identity);
        w.writeAttribute(QStringLiteral("Device"), b.device);
        w.writeAttribute(QStringLiteral("Plugin"), b.plugin);
        w.writeAttribute(QStringLiteral("Channel"), QString::number(b.channel));
        w.writeAttribute(QStringLiteral("Control"), b.control);
        w.writeAttribute(QStringLiteral("On"), b.on ? QStringLiteral("1") : QStringLiteral("0"));
        w.writeEndElement();
    }
    for (const Job &j : m_jobs)
    {
        w.writeStartElement(QStringLiteral("Job"));
        w.writeAttribute(QStringLiteral("Key"), j.job);
        w.writeAttribute(QStringLiteral("Identity"), j.identity);
        w.writeAttribute(QStringLiteral("Device"), j.device);
        w.writeAttribute(QStringLiteral("Plugin"), j.plugin);
        w.writeAttribute(QStringLiteral("Channel"), QString::number(j.channel));
        w.writeAttribute(QStringLiteral("Control"), j.control);
        w.writeEndElement();
    }
    w.writeEndElement();
    w.writeEndDocument();
    file.close();
    if (file.error() != QFile::NoError)
    {
        if (error != nullptr)
            *error = file.errorString();
        return false;
    }
    return true;
}

bool DeskRecord::readFile(const QString &path, DeskFile *out, QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
    {
        if (error != nullptr)
            *error = file.errorString();
        return false;
    }
    QXmlStreamReader xml(&file);
    if (!xml.readNextStartElement() || xml.name() != kFileRoot)
    {
        if (error != nullptr)
            *error = tr("This is not a desk file.");
        return false;
    }
    out->version = xml.attributes().value(QStringLiteral("Version")).toInt();
    while (xml.readNextStartElement())
    {
        if (xml.name() == QLatin1String("Job"))
        {
            const QXmlStreamAttributes a = xml.attributes();
            Job j;
            j.job = a.value(QStringLiteral("Key")).toString();
            j.identity = a.value(QStringLiteral("Identity")).toString();
            j.device = a.value(QStringLiteral("Device")).toString();
            j.plugin = a.value(QStringLiteral("Plugin")).toString();
            bool ok = false;
            const quint32 ch = a.value(QStringLiteral("Channel")).toUInt(&ok);
            j.channel = ok ? ch : kInvalid;
            j.control = a.value(QStringLiteral("Control")).toString();
            // A job a newer version knows and this one doesn't: skipped, and said.
            if (j.isSet() && ControlMap::consoleJobFromKey(j.job, nullptr))
                out->jobs << j;
            else
                ++out->skipped;
            xml.skipCurrentElement();
            continue;
        }
        if (xml.name() != QLatin1String("Role"))
        {
            if (out->version > kDeskFileVersion)
                ++out->skipped;
            xml.skipCurrentElement();
            continue;
        }
        const QXmlStreamAttributes a = xml.attributes();
        const QString key = a.value(QStringLiteral("Key")).toString();
        for (Role r : roles())
        {
            if (roleKey(r) != key)
                continue;
            Binding b;
            b.identity = a.value(QStringLiteral("Identity")).toString();
            b.device = a.value(QStringLiteral("Device")).toString();
            b.plugin = a.value(QStringLiteral("Plugin")).toString();
            bool ok = false;
            const quint32 ch = a.value(QStringLiteral("Channel")).toUInt(&ok);
            b.channel = ok ? ch : kInvalid;
            b.control = a.value(QStringLiteral("Control")).toString();
            b.on = a.value(QStringLiteral("On")).toString() != QLatin1String("0");
            out->roles[r] = b.isSet() ? b : Binding();
        }
        xml.skipCurrentElement();
    }
    if (xml.hasError())
    {
        if (error != nullptr)
            *error = tr("This is not a desk file: %1").arg(xml.errorString());
        return false;
    }
    return true;
}

QStringList DeskRecord::importReplaces(const QString &path, QString *error) const
{
    QStringList out;
    DeskFile in;
    if (!readFile(path, &in, error))
        return out;
    for (Role r : roles())
    {
        const Binding &now = m_bindings[r];
        const Binding &then = in.roles[r];
        if (!now.isSet() || (now.identity == then.identity && now.channel == then.channel))
            continue;
        const QString here = tr("%1: %2 on %3").arg(roleName(r), now.control, now.device);
        out << (then.isSet() ? tr("%1 becomes %2 on %3").arg(here, then.control, then.device)
                             : tr("%1 goes: the file has none").arg(here));
    }
    // Version 1 carries no console keys: this computer's stay as they are.
    if (in.version >= 2)
    {
        int gone = 0;
        for (const Job &j : m_jobs)
            gone += std::none_of(in.jobs.cbegin(), in.jobs.cend(), [&j](const Job &f) {
                        return f.identity == j.identity && f.channel == j.channel && f.job == j.job;
                    }) ? 1 : 0;
        if (gone == 1)
            out << tr("1 console key set here goes: the file doesn't have it");
        else if (gone > 1)
            out << tr("%1 console keys set here go: the file doesn't have them").arg(gone);
    }
    return out;
}

bool DeskRecord::importFrom(const QString &path, QString *error)
{
    if (isLocked())
    {
        if (error != nullptr)
            *error = lockedText();
        emit refused(lockedText());
        return false;
    }
    m_unlocked = false;     // Q319: one PIN, one change
    DeskFile in;
    if (!readFile(path, &in, error))
        return false;
    for (int r = 0; r < RoleCount; ++r)
        m_bindings[r] = in.roles[r];
    // Version 1 carries no console jobs: this computer's stay as they are.
    if (in.version >= 2)
        m_jobs = in.jobs;
    m_importNote = in.skipped > 0 ? tr("Skipped what this version doesn't know in the file (%1 part(s)).").arg(in.skipped)
                                  : QString();
    save();
    rebind();
    // Imported onto a key this computer uses otherwise (a page key, the show's GM): kept, never fired, said.
    QStringList off;
    for (const Job &j : std::as_const(m_jobs))
    {
        if (jobState(j) != JobOff)
            continue;
        off << tr("%1 %2 (%3)").arg(j.control, jobName(j.job), jobStateText(j));
    }
    if (!off.isEmpty())
        m_importNote += (m_importNote.isEmpty() ? QString() : QStringLiteral(" "))
                        + tr("Kept but off here: %1.").arg(off.join(QStringLiteral("; ")));
    emit changed();
    return true;
}

/*****************************************************************************
 * Learning
 *****************************************************************************/

bool DeskRecord::learn(Role role)
{
    if (!changeAllowed())
        return false;
    setLearning(true);
    m_learnRole = role;
    m_pendingKey = ~quint64(0);
    m_pendingPresses = 0;
    m_pendingReleased = false;
    m_faderSeen.clear();
    m_learnRefused.clear();
    // Never open for good: an open learn takes the next control touched.
    m_learnTimer->start(qMax(1, m_learnTimeoutMs));
    updateConnections();
    return true;
}

void DeskRecord::cancelLearn()
{
    if (m_learning)
        endLearn(QString());
}

void DeskRecord::endLearn(const QString &why)
{
    setLearning(false);
    m_learnTimer->stop();
    m_faderSeen.clear();
    m_learnRefused.clear();
    m_pendingKey = ~quint64(0);
    updateConnections();
    emit learnCancelled(why);
}

bool DeskRecord::isShowStop(quint32 universe, quint32 channel) const
{
    ControlMap *cm = m_doc != nullptr ? m_doc->controlMap() : nullptr;
    if (cm == nullptr)
        return false;
    for (const ControlMap::Binding &b : cm->bindingsOn(universe, channel))
        if (b.target.type == ControlMap::EmergencyStopTarget)
            return true;
    return false;
}

bool DeskRecord::isFaderOnProfile(quint32 universe, quint32 channel, bool *known) const
{
    *known = false;
    InputOutputMap *iom = m_doc->inputOutputMap();
    const QLCInputProfile *profile = iom == nullptr ? nullptr : iom->boardProfile(universe);
    const QLCInputChannel *ich = profile != nullptr ? profile->channel(channel) : nullptr;
    if (ich == nullptr)
        return false;
    *known = true;
    switch (ich->type())
    {
        case QLCInputChannel::Slider:
        case QLCInputChannel::Knob:
        case QLCInputChannel::Encoder:
            return true;
        default:
            return false;
    }
}

bool DeskRecord::isKnownButton(quint32 universe, quint32 channel) const
{
    bool known = false;
    const bool continuous = isFaderOnProfile(universe, channel, &known);
    if (known)
        return !continuous;
    const SurfaceLayout layout = layoutOf(universe);
    const int i = layout.isValid() ? layout.indexOf(channel) : -1;
    if (i < 0)
        return false;
    const SurfaceLayout::Kind kind = layout.controls().at(i).kind;
    return kind == SurfaceLayout::Button || kind == SurfaceLayout::Pad;
}

int DeskRecord::profileKind(quint32 universe, quint32 channel) const
{
    InputOutputMap *iom = m_doc != nullptr ? m_doc->inputOutputMap() : nullptr;
    const QLCInputProfile *profile = iom != nullptr ? iom->boardProfile(universe) : nullptr;
    const QLCInputChannel *ich = profile != nullptr ? profile->channel(channel) : nullptr;
    if (ich == nullptr)
        return -1;
    switch (ich->type())
    {
        case QLCInputChannel::Slider:
        case QLCInputChannel::Knob:
            return 0;
        case QLCInputChannel::Encoder:
            return 2;
        default:
            return 1;
    }
}

int DeskRecord::layoutKind(quint32 universe, quint32 channel) const
{
    const SurfaceLayout layout = layoutOf(universe);
    const int i = layout.isValid() ? layout.indexOf(channel) : -1;
    if (i < 0)
        return -1;
    switch (layout.controls().at(i).kind)
    {
        case SurfaceLayout::Button:
        case SurfaceLayout::Pad:
            return 1;
        case SurfaceLayout::Encoder:
            return 2;
        case SurfaceLayout::Indicator:
            return -1;
        default:
            return 0;
    }
}

bool DeskRecord::kindsAgreeNotForGrandMaster(quint32 universe, quint32 channel) const
{
    const int p = profileKind(universe, channel), l = layoutKind(universe, channel);
    return p > 0 && p == l;
}

bool DeskRecord::isEndlessEncoder(quint32 universe, quint32 channel) const
{
    InputOutputMap *iom = m_doc != nullptr ? m_doc->inputOutputMap() : nullptr;
    if (const QLCInputProfile *profile = iom != nullptr ? iom->boardProfile(universe) : nullptr)
        if (const QLCInputChannel *ich = profile->channel(channel))
            return ich->type() == QLCInputChannel::Encoder;
    const SurfaceLayout layout = layoutOf(universe);
    const int i = layout.isValid() ? layout.indexOf(channel) : -1;
    return i >= 0 && layout.controls().at(i).kind == SurfaceLayout::Encoder;
}

QString DeskRecord::grandMasterRefusal(quint32 universe, quint32 channel) const
{
    if (isKnownButton(universe, channel))
        return tr("%1 is a button: the Grand Master takes a fader or a knob.").arg(controlName(universe, channel));
    if (isEndlessEncoder(universe, channel))
        return tr("%1 is an endless encoder: the Grand Master takes a fader or a knob.")
            .arg(controlName(universe, channel));
    return QString();
}

QString DeskRecord::controlName(quint32 universe, quint32 channel) const
{
    ControlMap *cm = m_doc->controlMap();
    QString name = cm != nullptr ? cm->controlName(universe, channel) : QString();
    // "Universe 1 · Note 82, MIDI ch 1": the desk names its device itself.
    const int dot = name.indexOf(QStringLiteral(" · "));
    return dot >= 0 ? name.mid(dot + 3) : name;
}

void DeskRecord::refuseLearn(quint64 k, const QString &why)
{
    /* Refused once, refused for this learn: a fader's next values (down to
       0) must not start a press of their own and be taken as a button. */
    m_learnRefused.insert(k);
    m_faderSeen.remove(k);
    m_pendingKey = ~quint64(0);
    m_pendingPresses = 0;
    emit learnRefused(why);
}

void DeskRecord::finishLearn(quint32 universe, quint32 channel, uchar value)
{
    InputPatch *ip = m_doc->inputOutputMap()->inputPatch(universe);
    Binding b;
    b.identity = identityOfUniverse(universe);
    b.plugin = ip != nullptr && ip->plugin() != nullptr ? ip->plugin()->name() : QString();
    b.device = ip != nullptr ? ControllerJobs::midiModelName(ip->inputName()) : QString();
    b.channel = channel;
    b.control = controlName(universe, channel);
    b.on = true;
    const Role role = m_learnRole;
    setLearning(false);
    m_learnTimer->stop();
    m_faderSeen.clear();
    m_learnRefused.clear();
    m_pendingKey = ~quint64(0);
    // A role learned on a control another role had: that one gives it up.
    for (Role r : roles())
        if (r != role && m_bindings[r].isSet() && m_bindings[r].identity == b.identity
            && m_bindings[r].channel == channel)
            m_bindings[r] = Binding();
    m_bindings[role] = b;
    save();
    rebind();
    /* Q316: a Grand Master learned on another fader picks up like one
       found after a load: it waits until it reaches the master, from
       where the learn left it, never jumping the stage there. */
    if (role == GrandMaster)
    {
        m_gmPickup.rearmFromHand(value);
        notifyGrandMasterWaiting();
    }
    emit learned(role);
    emit changed();
}

void DeskRecord::learnHeard(quint32 universe, quint32 channel, uchar value)
{
    const quint64 k = controlKey(universe, channel);
    const QString name = controlName(universe, channel);
    if (identityOfUniverse(universe).isEmpty() || m_learnRefused.contains(k))
        return;
    // A hazard role never on GO's, Back's or a STOP's control (Q352/Q353).
    const QString refusal = learnRefusal(m_learnRole, universe, channel);
    if (!refusal.isEmpty())
    {
        if (value > 0)
            refuseLearn(k, refusal);
        return;
    }
    /* Q315: learned here, the show's emergency stop on this control would
       be blocked, and the show's STOP would GO or move the master. */
    if (m_learnRole != Stop && isShowStop(universe, channel))
    {
        if (value > 0)
            refuseLearn(k, tr("%1 is the show's emergency stop. Choose another control for %2.")
                               .arg(name, roleName(m_learnRole)));
        return;
    }
    bool known = false;
    const bool fader = isFaderOnProfile(universe, channel, &known);

    if (takesFader(m_learnRole))
    {
        if (known && !fader)
        {
            if (value > 0)
                refuseLearn(k, tr("%1 is a button. The Grand Master takes a fader.").arg(name));
            return;
        }
        if (known && fader)
        {
            finishLearn(universe, channel, value);
            return;
        }
        /* No profile: a fader is told by moving. Two values above 0 with no
           0 between are a fader; a press and a release with one value are
           a button. */
        QSet<int> &seen = m_faderSeen[k];
        if (value == 0)
        {
            if (seen.count() == 1)
                refuseLearn(k, tr("%1 is a button. The Grand Master takes a fader.").arg(name));
            else
                seen.clear();
            return;
        }
        seen.insert(value);
        if (seen.count() >= 2)
            finishLearn(universe, channel, value);
        return;
    }

    // A button: STOP, GO, Back.
    if (known && fader)
    {
        if (value > 0)
            refuseLearn(k, tr("%1 is a fader, knob or encoder. %2 takes a button.").arg(name, roleName(m_learnRole)));
        return;
    }
    if (value == 0)
    {
        if (k != m_pendingKey)
            return;
        m_pendingReleased = true;
        if (m_holdLearnTimer != nullptr)
            m_holdLearnTimer->stop();
        /* The Hold (second review, 9): pressed, held about a second, let
           go -- a button that lets go when the hand does. */
        if (m_learnRole == HazardHold && m_pendingAt.elapsed() < kHoldLearnMs)
        {
            refuseLearn(k, tr("Hold %1 down about a second, then let go: the Hazard hold is learned "
                              "from a press held, so it is a button that lets go with the hand.").arg(name));
            m_learnRefused.remove(k);       // the same button, held this time
            return;
        }
        // GO and Back: one press and its release.
        if (m_learnRole != Stop)
            finishLearn(universe, channel, value);
        return;
    }
    const bool fresh = k != m_pendingKey || !m_pendingAt.isValid() || m_pendingAt.elapsed() > m_confirmMs;
    if (fresh)
    {
        m_pendingKey = k;
        m_pendingValue = value;
        m_pendingReleased = false;
        m_pendingPresses = 1;
        m_pendingAt.start();
        if (m_learnRole == Stop)
            emit learnConfirming(Stop);
        // The Hold: a release must come (a latching button never lets go).
        if (m_learnRole == HazardHold)
        {
            if (m_holdLearnTimer == nullptr)
            {
                m_holdLearnTimer = new QTimer(this);
                m_holdLearnTimer->setSingleShot(true);
                connect(m_holdLearnTimer, &QTimer::timeout, this, [this]() {
                    if (!m_learning || m_learnRole != HazardHold || m_pendingReleased
                        || m_pendingKey == ~quint64(0))
                        return;
                    refuseLearn(m_pendingKey, tr("No release came: a latching or toggle button stays on "
                                                 "when the hand lets go, so it can't be the Hazard hold. "
                                                 "Choose a momentary button."));
                });
            }
            m_holdLearnTimer->start(kHoldReleaseMs);
            emit learnConfirming(HazardHold);
        }
        return;
    }
    if (!m_pendingReleased)
    {
        // No release between: a held button repeats its value, a fader does not.
        if (value != m_pendingValue)
            refuseLearn(k, tr("%1 sends a range of values: it is a fader or knob, not a button. "
                           "%2 takes a button.").arg(name, roleName(m_learnRole)));
        return;
    }
    // STOP: pressed, released, pressed again. The second press is the learn's.
    m_swallow.insert(k);
    m_swallowAt.insert(k, now());
    m_swallowSeen.remove(k);
    finishLearn(universe, channel, value);
}

/*****************************************************************************
 * Input
 *****************************************************************************/

void DeskRecord::updateConnections()
{
    InputOutputMap *iom = m_doc != nullptr ? m_doc->inputOutputMap() : nullptr;
    if (iom == nullptr)
        return;
    const bool want = m_learning || anySet() || !m_down.isEmpty() || chordBoardPatched();
    if (want == m_inputConnected)
        return;
    if (want)
        connect(iom, &InputOutputMap::inputValueChanged, this, &DeskRecord::handleInput);
    else
    {
        disconnect(iom, &InputOutputMap::inputValueChanged, this, &DeskRecord::handleInput);
        // Deaf now: a Shift held is never heard let go.
        m_shiftDown.clear();
        for (const quint32 u : m_shiftLit.values())
            shiftLampOff(u);
    }
    m_inputConnected = want;
}

void DeskRecord::handleInput(quint32 universe, quint32 channel, uchar value)
{
    if (universe == ControlMap::KeyboardUniverse)
    {
        // A key while a hazard role learns: refused, and said why.
        if (m_learning && value > 0)
        {
            const QString why = learnRefusal(m_learnRole, universe, channel);
            if (!why.isEmpty())
                emit learnRefused(why);
        }
        return;
    }
    const quint64 k = controlKey(universe, channel);
    /* The board's two-control stop, whatever else the key does. A device
       that came back dumps its state first: a chord key "down" with no
       release since is the dump's, never half of a stop (ControlMap's rule
       for a trigger: a release, then a press). */
    ControlMap *dumpRule = m_doc != nullptr ? m_doc->controlMap() : nullptr;
    const bool chordKey = isChordKey(universe, channel) && dumpRule != nullptr;
    /* Asked of every chord key's value, its release too: a release heard
       here arms its next press as real whether or not the Control Map hears
       it (a chord 250-500 ms after a replug is the operator's). */
    if (!(chordKey && dumpRule->isTriggerDump(universe, channel, value,
                                              tr("the stop chord's %1").arg(controlName(universe, channel)))))
        chordInput(universe, channel, value);
    if (value == 0)
    {
        auto h = m_stopHold.find(k);
        if (h != m_stopHold.end())
            h->released = true;
    }

    Role role = Stop;
    const bool desk = isDeskControl(universe, channel, &role);

    // Shift let go with the desk's roles cleared meanwhile: its lamp still goes out.
    if (value == 0 && !anySet() && m_shiftLit.contains(universe) && channel == layoutOf(universe).shiftChannel())
    {
        m_shiftDown.remove(universe);
        shiftLampOff(universe);
    }
    /* The board's Shift key and its fader's touch sensor: not roles, but
       the guards and the motor read them. */
    if (anySet())
    {
        const SurfaceLayout lay = layoutOf(universe);
        if (lay.isValid() && channel == lay.shiftChannel())
        {
            const bool was = m_shiftDown.contains(universe);
            if (value > 0)
                m_shiftDown.insert(universe);
            else
                m_shiftDown.remove(universe);
            if (was != (value > 0))
                if (SurfaceSetup *ss = m_doc->surfaceSetup())
                    ss->boardLog()->note(universe, value > 0 ? tr("Shift held (%1)").arg(lay.shortName())
                                                             : tr("Shift let go (%1)").arg(lay.shortName()));
            lampShift(universe, channel, value > 0);
        }
        if (isGmTouch(universe, channel))
        {
            if (value > 0)
            {
                /* A touch strip jumps to the finger: this touch picks up,
                   counting only near the master (the APC64's strip 8). */
                if (lay.touchPicksUp() && lay.roleChannel(QStringLiteral("gm")) == m_bindings[GrandMaster].channel)
                    m_gmPickup.touchBegan();
                m_gmTouched = true;
                m_gmTouchSeenAt = now();
                if (m_gmSettle != nullptr)
                    m_gmSettle->stop();
                watchGrandMasterTouch();
            }
            else
            {
                /* Review S3: sent only when the master moved meanwhile (the
                   hand, or a fade held back while touched). A touch of the
                   P1-M's fader 8 as group 8 (Master dark) sends nothing. */
                handReleased();
            }
        }
    }

    /* A mixer board in its Timeline mode (BoardTransport::owns(), the P1-M's
       TRACK): its PLAY plays the Timeline, not the Run tab's list. Shift+STOP
       is never taken from the desk: the emergency stop stays one chord away. */
    if (desk && m_doc->controlMap() != nullptr && m_doc->controlMap()->transport()->owns(universe, channel)
        && !(value == 0 && m_down.contains(k)))
        return;

    /* The press that taught a role is not a press of it, until its release.
       A release that was lost (a cable pulled, a toggle-mode button) must
       not swallow the first real press for long: the first value after it
       may be the held press repeating; a second one, or a second of quiet,
       is a real press (as ControlMap's emergency stop). */
    if (m_swallow.contains(k))
    {
        if (value == 0)
        {
            endSwallow(k);
            return;
        }
        if (m_swallowSeen.contains(k) || now() - m_swallowAt.value(k, now()) > 1000)
        {
            endSwallow(k);
        }
        else
        {
            m_swallowSeen.insert(k);
            return;
        }
    }
    /* A device that came back dumps its state (phase R): the Control Map's
       one rule for each, never a copy. The STOP: at most one value ignored
       per replug (an extra ALL OFF beats a missed one); GO and Back below:
       its burst, then a release before a press. */
    ControlMap *cm = m_doc->controlMap();
    if (desk && role == Stop && cm != nullptr && cm->isStateDump(universe, channel, value))
        return;
    // The desk's STOP comes before anything, a learn included.
    if (desk && role == Stop && value > 0)
    {
        /* A board that asks for Shift: a bare STOP does nothing, and says so.
           Held, it says it once. */
        const bool chordStop = chordGuardsStop(universe, channel);
        if (chordStop && chordPartnerDown(universe, channel))
            return;                     // the chord's second press: chordInput() stopped, or said why not
        // Shift does not count as held for a STOP that is the Shift key itself.
        const bool shiftIsStop = channel == layoutOf(universe).shiftChannel();
        if (chordStop || (shiftGuardsStop(universe) && (!shiftHeld(universe) || shiftIsStop)))
        {
            /* A STOP stuck on the Shift key because the layout's own key is taken: the
               footer must not promise a stop that is not there. */
            QString relearn;
            if (shiftIsStop)
            {
                const SurfaceLayout lay0 = layoutOf(universe);
                const quint32 to = lay0.roleChannel(QStringLiteral("stop"));
                bool taken = to == kInvalid;
                for (Role r : roles())
                    if (r != Stop && m_bindings[r].isSet() && m_bindings[r].channel == to)
                        taken = true;
                if (!taken && cm != nullptr && !cm->bindingsOn(universe, to).isEmpty())
                    taken = true;
                if (taken && to != kInvalid)
                    relearn = stopNeedsRelearning(universe, lay0);
            }
            if (m_down.contains(k))
                return;
            m_down.insert(k);
            if (!relearn.isEmpty())
            {
                if (SurfaceSetup *ss = m_doc->surfaceSetup())
                    ss->boardLog()->note(universe, tr("STOP refused: Shift (channel %1) is not held")
                                                       .arg(layoutOf(universe).shiftChannel()));
                emit refused(relearn);
                return;
            }
            /* Q397 A: the printed STOP alone is an ordinary stop (the running
               cue lists released) -- never from a replugged board's dump: GO's
               strict rule, a release then a press (review S2). */
            if (bareStopIsDump(universe, channel, value))
                return;
            bareStop(universe, channel, chordStop);
            return;
        }
        if (SurfaceSetup *ss = m_doc->surfaceSetup())
            ss->boardLog()->note(universe, shiftGuardsStop(universe) ? tr("STOP with Shift held: stop")
                                                                     : tr("STOP: the desk stops"));
        stopPressed(k, value);
        return;
    }
    // So do the spotter's Kill and their Hold let go of: back to safe.
    if (desk && ((role == HazardKill && value > 0) || (role == HazardHold && value == 0)))
    {
        hazardInput(role, k, universe, channel, value);
        if (role == HazardKill)
            return;
    }
    if (desk && role == Stop && value == 0)
    {
        m_down.remove(k);
        bareStopIsDump(universe, channel, value);   // a release arms its next press (strict rule)
    }

    if (m_learning)
    {
        /* Another role's control is not a new choice (re-learning a role's
           own is), and it still does its job: a learn left open never
           takes the desk's GO, Back or Grand Master away. */
        if (!desk || role == m_learnRole)
        {
            learnHeard(universe, channel, value);
            return;
        }
        if (value > 0 && !m_learnRefused.contains(k))
        {
            m_learnRefused.insert(k);   // said once, not on every value of a fader
            emit learnRefused(tr("%1 is already this computer's %2. Choose another control.")
                                  .arg(controlName(universe, channel), roleName(role)));
        }
    }

    if (!desk)
    {
        sayRoleElsewhere(universe, channel, value, k);
        return;
    }
    /* A controller's setup is listening to this board (Identify Lamps):
       its presses pair lamps, they do no job. The STOP went above. */
    if (value > 0 && m_doc != nullptr && m_doc->inputOutputMap()->isSetupHeld(universe))
        return;
    switch (role)
    {
        case GrandMaster:
            grandMaster(value);
            break;
        case Go:
        case Back:
            /* The device's dump after a replug is no press (an unwanted GO is
               worse than a missed one), and the key counts as held: one
               really held across the replug resending (aftertouch, an axis)
               GOes only after a release then a press, as the PMJ's Go. */
            if (cm != nullptr
                && cm->isTriggerDump(universe, channel, value, tr("this computer's %1").arg(roleName(role))))
            {
                m_down.insert(k);
                break;
            }
            // One press, the edge from 0 (a held button resending is the one press).
            if (value == 0)
            {
                m_down.remove(k);
                break;
            }
            if (m_down.contains(k))
                break;
            /* Assign to Control… is open: a press finds the control there
               and fires nothing (phase A). The STOP above still stops; the
               Grand Master still follows its fader. */
            if (m_doc->inputOutputMap() != nullptr && m_doc->inputOutputMap()->assignListening())
                break;
            /* Review B1: on the P1-M PLAY sits between STOP and RECORD. A
               finger catching it as the hand lands on the chord, or lifts
               off it, must not release the stop just made: no release while
               a chord key is down or for kChordReleaseMs after. */
            if (role == Go && !layoutOf(universe).stopChord().isEmpty() && chordHandOn(universe)
                && m_doc->outputRuleKeeper() != nullptr && m_doc->outputRuleKeeper()->emergencyStopped())
            {
                m_down.insert(k);
                const QList<quint32> chord = layoutOf(universe).stopChord();
                refusedOverStop(tr("Let go of %1, then press %2.")
                                    .arg(guardedWords(universe, chord.first(), QStringLiteral("stop")),
                                         controlName(universe, channel).toUpper()),
                                true);
                break;
            }
            /* After an emergency stop, the GO that would release it needs
               Shift on a board that asks for it: Shift+GO. Back, and GO with
               no stop to release, are as ever. */
            if (role == Go && shiftGuardsRelease(universe) && !shiftHeld(universe)
                && m_doc->outputRuleKeeper() != nullptr && m_doc->outputRuleKeeper()->emergencyStopped())
            {
                m_down.insert(k);
                const SurfaceLayout lay = layoutOf(universe);
                const QString words = guardedWords(universe, channel, QStringLiteral("go"));
                refusedOverStop(words.isEmpty() ? tr("%1: stopped. Shift+Play releases the stop.").arg(lay.shortName())
                                                : tr("%1: stopped. %2 releases the stop.").arg(lay.shortName(), words),
                                true);
                break;
            }
            m_down.insert(k);
            /* A mixer board in its Timeline mode (BoardTransport): its PLAY
               is not the Run tab's GO. After a stop, PLAY (Shift+PLAY where
               the map asks for Shift) only releases the stop; the cue list
               does not move. */
            if (role == Go && m_doc->controlMap() != nullptr
                && m_doc->controlMap()->transport()->mode(universe) == BoardTransport::Timeline
                && m_doc->outputRuleKeeper() != nullptr && m_doc->outputRuleKeeper()->emergencyStopped())
            {
                m_doc->outputRuleKeeper()->noteGo();
                if (SurfaceSetup *ss = m_doc->surfaceSetup())
                    ss->boardLog()->note(universe, tr("Stop released (the Timeline mode: no GO)"));
                emit fired(tr("Stop released"));
                break;
            }
            // Shift + Back: to the beginning; nothing plays until GO.
            goPressed(role == Back, role == Back && shiftHeld(universe));
            break;
        case HazardHold:
        case HazardArm:
        case HazardKill:
        case HazardLockout:
            hazardInput(role, k, universe, channel, value);
            break;
        case Stop:
            break;
    }
}

/*****************************************************************************
 * Console jobs (board Q431-Q436, docs/design/SURFACES_STATIC.md S3b/S3c)
 *****************************************************************************/

int DeskRecord::jobIndex(const QString &identity, quint32 channel) const
{
    for (int i = 0; i < m_jobs.size(); ++i)
        if (m_jobs.at(i).identity == identity && m_jobs.at(i).channel == channel)
            return i;
    return -1;
}

QList<DeskRecord::Job> DeskRecord::jobsOf(const QString &identity) const
{
    QList<Job> out;
    for (const Job &j : m_jobs)
        if (j.identity == identity)
            out << j;
    return out;
}

QStringList DeskRecord::jobBoards() const
{
    QStringList out;
    for (const Job &j : m_jobs)
        if (!out.contains(j.identity))
            out << j.identity;
    return out;
}

bool DeskRecord::isDeskJobControl(quint32 universe, quint32 channel, QString *job) const
{
    const auto it = m_liveJobs.constFind(controlKey(universe, channel));
    if (it == m_liveJobs.constEnd())
        return false;
    if (job != nullptr)
        *job = it.value();
    return true;
}

bool DeskRecord::isJobLive(const Job &job) const
{
    for (auto it = m_liveJobs.constBegin(); it != m_liveJobs.constEnd(); ++it)
        if (quint32(it.key() & 0xFFFFFFFF) == job.channel && it.value() == job.job
            && identityOfUniverse(quint32(it.key() >> 32)) == job.identity)
            return true;
    return false;
}

QString DeskRecord::jobName(const QString &job) const
{
    ControlMap::Target t;
    ControlMap *cm = m_doc != nullptr ? m_doc->controlMap() : nullptr;
    if (cm == nullptr || !ControlMap::consoleJobFromKey(job, &t))
        return job;
    return cm->targetName(t);
}

QString DeskRecord::jobStateText(const Job &job) const
{
    if (isJobLive(job))
        return tr("live");
    InputOutputMap *iom = m_doc != nullptr ? m_doc->inputOutputMap() : nullptr;
    ControlMap::Target t;
    if (!ControlMap::consoleJobFromKey(job.job, &t))
        return tr("a job this version doesn't know: kept, never fired");
    if (iom != nullptr)
        for (quint32 u = 0; u < iom->universesCount(); ++u)
            if (identityOfUniverse(u) == job.identity)
            {
                if (iom->getUniversePassthrough(int(u)))
                    continue;
                // Its board is here: something else has its control now.
                const QString here = jobProblemHere(u, job.channel, t);
                if (!here.isEmpty())
                    return tr("not used: %1").arg(here);
                const QString why = jobRefusal(u, job.channel, job.job);
                return why.isEmpty() ? tr("not used here") : tr("not used: %1").arg(why);
            }
    return linesOf(job.identity).isEmpty() ? tr("%1 is not connected").arg(job.device)
                                           : tr("%1 is not patched in this show").arg(job.device);
}

QString DeskRecord::jobRefusal(quint32 universe, quint32 channel, const QString &job) const
{
    ControlMap::Target t;
    if (!ControlMap::consoleJobFromKey(job, &t))
        return tr("That is not a console job.");
    if (universe == ControlMap::KeyboardUniverse)
        return tr("A computer key's job stays the show's: give this computer's %1 a key of a board.")
            .arg(jobName(job));
    const QString id = boardIdentity(universe);
    if (id.isEmpty())
        return tr("That board is not patched here.");
    const QString name = controlName(universe, channel);
    // Never a role's control: STOP, GO, Back, the Grand Master, a hazard's.
    for (Role r : roles())
        if (m_bindings[r].isSet() && m_bindings[r].identity == id && m_bindings[r].channel == channel)
            return tr("%1 is this computer's %2: give %3 another control.").arg(name, roleName(r), jobName(job));
    // The checks a live job meets too (rebind()): the Shift, the stop chord, a page key, ...
    const QString here = jobProblemHere(universe, channel, t);
    if (!here.isEmpty())
        return tr("%1: give %2 another control.").arg(here, jobName(job));
    if (isEndlessEncoder(universe, channel))
        return tr("%1 is an endless encoder: give %2 a key or a fader.").arg(name, jobName(job));
    bool known = false;
    const bool fader = isFaderOnProfile(universe, channel, &known);
    if (!known)
    {
        const int kind = layoutKind(universe, channel);
        known = kind >= 0;
        // An endless encoder is no level; a key no fader.
        if (kind == 2)
            return tr("%1 is an endless encoder: give %2 a key or a fader.").arg(name, jobName(job));
        if (known && (kind == 0) != ControlMap::isFaderJob(t.type))
            return ControlMap::isFaderJob(t.type) ? tr("%1 takes a fader.").arg(jobName(job))
                                                  : tr("%1 takes a key.").arg(jobName(job));
    }
    else if (fader != ControlMap::isFaderJob(t.type))
    {
        return ControlMap::isFaderJob(t.type) ? tr("%1 takes a fader.").arg(jobName(job))
                                              : tr("%1 takes a key.").arg(jobName(job));
    }
    return QString();
}

bool DeskRecord::setJob(quint32 universe, quint32 channel, const QString &job, QString *why)
{
    auto refuse = [why](const QString &text) {
        if (why != nullptr)
            *why = text;
        return false;
    };
    const QString no = jobRefusal(universe, channel, job);
    if (!no.isEmpty())
        return refuse(no);
    // Q436: the show's PIN, as every desk change (Q319).
    if (isLocked())
    {
        emit refused(lockedText());
        return refuse(lockedText());
    }
    m_unlocked = false;
    const QString id = boardIdentity(universe);
    Job j;
    j.identity = id;
    deviceOn(universe, &j.plugin, &j.device);
    j.channel = channel;
    j.control = controlName(universe, channel);
    j.job = job;
    // One control per job on a board: the same job elsewhere on it moves here.
    for (int i = m_jobs.size() - 1; i >= 0; --i)
        if (m_jobs.at(i).identity == id && (m_jobs.at(i).channel == channel || m_jobs.at(i).job == job))
            m_jobs.removeAt(i);
    m_jobs << j;
    save();
    rebind();
    emit changed();
    return true;
}

bool DeskRecord::clearJob(quint32 universe, quint32 channel)
{
    return clearJob(boardIdentity(universe), channel);
}

bool DeskRecord::clearJob(const QString &identity, quint32 channel)
{
    const int i = jobIndex(identity, channel);
    if (identity.isEmpty() || i < 0)
        return false;
    if (isLocked())
    {
        emit refused(lockedText());
        return false;
    }
    m_unlocked = false;
    m_jobs.removeAt(i);
    save();
    rebind();
    emit changed();
    return true;
}

bool DeskRecord::setJobs(const QList<Job> &jobs)
{
    if (isLocked())
    {
        emit refused(lockedText());
        return false;
    }
    m_unlocked = false;
    if (m_jobs == jobs)
        return true;
    m_jobs = jobs;
    save();
    rebind();
    emit changed();
    return true;
}

bool DeskRecord::seedJobsFor(quint32 universe, const QString &identity, const QList<SurfaceLayout::Role> &console,
                             QStringList *seededJobs)
{
    const QString cueKey = settingsGroup() + QLatin1Char('/') + kSeededCueJobs;
    QStringList seededCue = QSettings().value(cueKey).toStringList();
    const bool seenBefore = seededJobs->contains(identity);
    const bool cueSeen = seenBefore && seededCue.contains(identity);
    if (cueSeen || m_holdJobSeeding)
        return false;
    // Played live in this show: given when it is a Show console again.
    if (isBusking(universe))
        return false;
    /* A board first plugged in during a show gets its console keys when the
       show is back in Design (a key never takes on a job mid-show). */
    if (m_doc->mode() == Doc::Operate)
        return false;
    if (!seenBefore)
        *seededJobs << identity;
    if (!seededCue.contains(identity))
        seededCue << identity;
    QSettings().setValue(cueKey, seededCue);
    ControlMap *cm = m_doc->controlMap();
    SurfaceBoardLog *log = m_doc->surfaceSetup() != nullptr ? m_doc->surfaceSetup()->boardLog() : nullptr;
    bool any = false;
    QStringList given;
    // The show's other listeners on these keys (a VC widget...): the same lookup as Move's.
    QList<quint32> channels;
    for (const SurfaceLayout::Role &r : console)
        channels << r.channel;
    const QHash<quint32, QString> taken = m_takenProvider ? m_takenProvider(universe, channels)
                                                          : QHash<quint32, QString>();
    for (const SurfaceLayout::Role &r : console)
    {
        ControlMap::Target t;
        if (!r.seed || !ControlMap::consoleJobFromRole(r.role, &t))
            continue;
        // Seeded before: only the keys added since (a cleared key stays cleared).
        if (ControlMap::isEditJob(t.type) ? cueSeen : seenBefore)
            continue;
        if (taken.contains(r.channel))
        {
            if (log != nullptr)
                log->note(universe, tr("%1 not given %2: the show's %3 listens to it")
                                        .arg(controlName(universe, r.channel), jobName(ControlMap::consoleJobKey(t)),
                                             taken.value(r.channel)));
            continue;
        }
        if (jobIndex(identity, r.channel) >= 0)
            continue;
        const QString key = ControlMap::consoleJobKey(t);
        const QString name = controlName(universe, r.channel);
        const QString no = jobRefusal(universe, r.channel, key);
        if (!no.isEmpty())
        {
            if (log != nullptr)
                log->note(universe, tr("%1 not given %2: %3").arg(name, jobName(key), no));
            continue;
        }
        /* A trigger of the open show's own on it (not the same job): left to
           it, as a role's default is (Q309); give the job on the map. */
        bool other = false;
        if (cm != nullptr)
            for (const ControlMap::Binding &b : cm->bindingsOn(universe, r.channel))
                other = other || b.target != t;
        if (other)
        {
            if (log != nullptr)
                log->note(universe, tr("%1 not given %2: the show has a trigger there").arg(name, jobName(key)));
            continue;
        }
        Job j;
        j.identity = identity;
        deviceOn(universe, &j.plugin, &j.device);
        j.channel = r.channel;
        j.control = name;
        j.job = key;
        m_jobs << j;
        if (!m_showWasReady)
            m_justSeeded << j;      // checked against the first show that is ready
        given << tr("%1 %2").arg(name, jobName(key));
        any = true;
    }
    if (any && log != nullptr)
        log->note(universe, tr("This computer's console keys: %1").arg(given.join(QStringLiteral(", "))));
    return any;
}

void DeskRecord::forgetJobsSeeded(const QString &identity)
{
    QStringList seededJobs = QSettings().value(settingsGroup() + QLatin1Char('/') + kSeededJobs).toStringList();
    if (seededJobs.removeAll(identity) > 0)
        QSettings().setValue(settingsGroup() + QLatin1Char('/') + kSeededJobs, seededJobs);
    QStringList seededCue = QSettings().value(settingsGroup() + QLatin1Char('/') + kSeededCueJobs).toStringList();
    if (seededCue.removeAll(identity) > 0)
        QSettings().setValue(settingsGroup() + QLatin1Char('/') + kSeededCueJobs, seededCue);
}

int DeskRecord::moveShowJobs(QString *summary, QStringList *kept, const QHash<quint64, QString> &taken)
{
    ControlMap *cm = m_doc != nullptr ? m_doc->controlMap() : nullptr;
    if (cm == nullptr)
        return 0;
    const QList<ControlMap::Binding> show = cm->showConsoleJobs();
    if (show.isEmpty())
        return 0;
    if (isLocked())
    {
        emit refused(lockedText());
        if (summary != nullptr)
            *summary = lockedText();
        return -1;
    }
    m_unlocked = false;
    MoveUndo undo;
    undo.valid = true;
    QList<ControlMap::Binding> moved;
    QStringList names, left;
    for (const ControlMap::Binding &b : show)
    {
        const QString key = ControlMap::consoleJobKey(b.target);
        const QString id = identityOfUniverse(b.universe);
        QString why = jobRefusal(b.universe, b.channel, key);
        /* Another trigger of the show's on the key, at any place (Q296: a
           cue GO only in Song 2): moved, this computer's job would have the
           key alone and fire there. Left as the show's, and said. */
        if (why.isEmpty())
        {
            QStringList others;
            for (const ControlMap::Binding &o : cm->bindingsOn(b.universe, b.channel))
                if (o.target != b.target)
                    others << tr("%1 (%2)").arg(cm->targetName(o.target), cm->placeName(o.place));
            if (!others.isEmpty())
                why = tr("the show also has %1 on it").arg(others.join(QStringLiteral(", ")));
            // Another of the show's listeners there (a Virtual Console widget...): it would go deaf.
            else if (taken.contains(controlKey(b.universe, b.channel)))
                why = tr("the show's %1 listens to it").arg(taken.value(controlKey(b.universe, b.channel)));
        }
        const int at = why.isEmpty() ? jobIndex(id, b.channel) : -1;
        if (at >= 0 && m_jobs.at(at).job != key)
            why = tr("this computer's %1 is there").arg(jobName(m_jobs.at(at).job));
        if (!why.isEmpty())
        {
            left << tr("%1 on %2: %3").arg(cm->targetName(b.target), cm->controlName(b.universe, b.channel), why);
            continue;
        }
        if (at < 0)
        {
            InputPatch *ip = m_doc->inputOutputMap()->inputPatch(b.universe);
            Job j;
            j.identity = id;
            j.plugin = ip != nullptr && ip->plugin() != nullptr ? ip->plugin()->name() : QString();
            j.device = ip != nullptr ? ControllerJobs::midiModelName(ip->inputName()) : QString();
            j.channel = b.channel;
            j.control = controlName(b.universe, b.channel);
            j.job = key;
            m_jobs << j;
            undo.added << j;
        }
        moved << b;
        names << cm->targetName(b.target);
    }
    if (kept != nullptr)
        *kept = left;
    if (moved.isEmpty())
    {
        if (summary != nullptr)
            *summary = tr("Nothing moved: %1").arg(left.join(QStringLiteral("; ")));
        return 0;
    }
    /* This computer's copies live first (ControlMap::slotDeskChanged() runs
       on changed(), at once): a press between the two halves acts once,
       as this computer's. Only then are the show's taken off. */
    save();
    rebind();
    emit changed();
    for (const ControlMap::Binding &b : std::as_const(moved))
        cm->removeBinding(b.target);
    undo.show = moved;
    m_moveUndo = undo;
    if (summary != nullptr)
        *summary = moved.size() == 1
                       ? tr("Moved 1 console job to this computer: %1.").arg(names.join(QStringLiteral(", ")))
                       : tr("Moved %1 console jobs to this computer: %2.").arg(moved.size())
                             .arg(names.join(QStringLiteral(", ")));
    return int(moved.size());
}

bool DeskRecord::undoMove()
{
    if (!m_moveUndo.valid || isLocked())
        return false;
    ControlMap *cm = m_doc->controlMap();
    // The show's copies first (silent beside this computer's), then the table as it was.
    for (const ControlMap::Binding &b : std::as_const(m_moveUndo.show))
        cm->setBinding(b, true);
    // Only what the Move added: a console key changed since stays as it is now.
    for (const Job &added : std::as_const(m_moveUndo.added))
        m_jobs.removeAll(added);
    m_moveUndo = MoveUndo();
    save();
    rebind();
    emit changed();
    return true;
}

bool DeskRecord::neverOfferFor(const QString &showPath)
{
    if (showPath.isEmpty())
        return false;
    const QStringList never = QSettings().value(settingsGroup() + QLatin1Char('/') + kNeverOffer).toStringList();
    return never.contains(QFileInfo(showPath).absoluteFilePath());
}

void DeskRecord::setNeverOfferFor(const QString &showPath, bool never)
{
    if (showPath.isEmpty())
        return;
    const QString path = QFileInfo(showPath).absoluteFilePath();
    QStringList list = QSettings().value(settingsGroup() + QLatin1Char('/') + kNeverOffer).toStringList();
    list.removeAll(path);
    if (never)
        list << path;
    QSettings().setValue(settingsGroup() + QLatin1Char('/') + kNeverOffer, list);
}

bool DeskRecord::hasJobOn(quint32 universe, quint32 channel) const
{
    const QString id = boardIdentity(universe);
    return !id.isEmpty() && jobIndex(id, channel) >= 0;
}

QString DeskRecord::jobProblemHere(quint32 universe, quint32 channel, const ControlMap::Target &job) const
{
    const QString name = controlName(universe, channel);
    if (isBusking(universe))
        return tr("%1: this board is set to Busking in this show, so its keys are free").arg(name);
    Role role = Stop;
    if (deskControlOn(universe, channel, &role))
        return tr("%1 is this computer's %2").arg(name, roleName(role));
    const SurfaceLayout lay = layoutOf(universe);
    const quint32 shift = lay.isValid() ? lay.shiftChannel() : kInvalid;
    if (shift != kInvalid && shift == channel)
        return tr("%1 is this board's Shift").arg(name);
    if (isChordKey(universe, channel))
        return tr("%1 is a key of this board's stop chord (%2)").arg(name, stopWords(universe));
    if (isShowStop(universe, channel))
        return tr("%1 is the show's emergency stop").arg(name);
    // Page keys always win (they are this computer's, and the board's way between pages).
    ControlMap *cm = m_doc != nullptr ? m_doc->controlMap() : nullptr;
    /* Page keys win in Design, where the pages act. In Operate this
       computer's console key wins, Edit Live on or off: a key never goes
       dead mid-show (the page keys on other keys still page; this one is
       static, so the pages leave it). */
    if (m_doc != nullptr && m_doc->mode() == Doc::Design && cm != nullptr && cm->surfacePages() != nullptr
        && cm->surfacePages()->isActive(universe) && !cm->surfacePages()->keyJob(universe, channel).isEmpty())
        return tr("%1: this key is a page key now (%2)").arg(name, cm->surfacePages()->keyJob(universe, channel));
    // Seeded before this show was ready, and a listener of this show's has the key: off for this show.
    const auto taken = m_showTaken.constFind(boardIdentity(universe) + QLatin1Char('|') + QString::number(channel));
    if (taken != m_showTaken.constEnd())
        return tr("%1: the show's %2 listens to it").arg(name, taken.value());
    // The show's own Grand Master input (the Virtual Console's): it never goes deaf.
    InputOutputMap *iom = m_doc != nullptr ? m_doc->inputOutputMap() : nullptr;
    if (iom != nullptr && iom->isShowGrandMasterInput(universe, channel))
        return tr("%1 is the show's Grand Master input (Virtual Console)").arg(name);
    // Two controls for the dangerous ones (the operator rules): a board with a Shift only.
    if (ControlMap::isGuardedJob(job.type) && shift == kInvalid)
        return tr("%1 takes two controls, Shift and the key: this board has no Shift key")
            .arg(cm != nullptr ? cm->targetName(job) : name);
    return QString();
}

QList<SurfaceLayout::Role> DeskRecord::offeredTypeRoles(quint32 universe) const
{
    QList<SurfaceLayout::Role> out;
    InputOutputMap *iom = m_doc != nullptr ? m_doc->inputOutputMap() : nullptr;
    InputPatch *ip = iom != nullptr ? iom->inputPatch(universe) : nullptr;
    if (ip == nullptr || ip->profile() == nullptr || !ip->profile()->isSurfaceType()
        || SurfaceLayout::forProfile(ip->profileName()).isValid())
        return out;
    QList<SurfaceLayout::Role> roles;
    SurfaceLayout::typeRolesOf(ip->profile(), true, &roles, nullptr);
    // Never the STOP: with no drawing nothing says how this board guards it (a bare key is no stop).
    for (const SurfaceLayout::Role &r : std::as_const(roles))
        if (r.role != QLatin1String("stop"))
            out << r;
    return out;
}

QList<DeskRecord::Role> DeskRecord::useTypeRoles(quint32 universe, const QSet<quint32> &taken, QStringList *notes)
{
    QList<Role> out;
    auto say = [notes](const QString &text) {
        if (notes != nullptr)
            *notes << text;
    };
    const QList<SurfaceLayout::Role> offered = offeredTypeRoles(universe);
    if (offered.isEmpty())
        return out;
    if (m_doc->mode() == Doc::Operate)
    {
        say(tr("Not while the show runs: set the board up in Design."));
        return out;
    }
    if (isLocked())
    {
        emit refused(lockedText());
        say(lockedText());
        return out;
    }
    m_unlocked = false;
    const QString id = identityOfUniverse(universe);
    InputPatch *ip = m_doc->inputOutputMap()->inputPatch(universe);
    if (id.isEmpty() || ip == nullptr)
        return out;
    ControlMap *cm = m_doc->controlMap();
    for (const SurfaceLayout::Role &lr : offered)
    {
        bool known = false;
        Role role = Stop;
        for (Role r : roles())
            if (roleKey(r) == lr.role)
            {
                role = r;
                known = true;
            }
        if (!known)
            continue;
        const QString name = controlName(universe, lr.channel);
        if (taken.contains(lr.channel))
        {
            say(tr("%1 not given to %2: the show uses it (listed under Who has it now).").arg(roleName(role), name));
            continue;
        }
        if (cm != nullptr && !cm->bindingsOn(universe, lr.channel).isEmpty())
        {
            say(tr("%1 not given to %2: the show's %3 is on it.")
                    .arg(roleName(role), name, cm->targetName(cm->bindingsOn(universe, lr.channel).first().target)));
            continue;
        }
        bool other = false;
        for (Role r : roles())
            if (r != role && m_bindings[r].isSet() && m_bindings[r].identity == id && m_bindings[r].channel == lr.channel)
                other = true;
        if (other || hasJobOn(universe, lr.channel))
        {
            say(tr("%1 not given to %2: this computer uses that control already.").arg(roleName(role), name));
            continue;
        }
        if (role == GrandMaster && !grandMasterRefusal(universe, lr.channel).isEmpty())
        {
            say(grandMasterRefusal(universe, lr.channel));
            continue;
        }
        Binding b;
        b.identity = id;
        b.plugin = ip->plugin() != nullptr ? ip->plugin()->name() : QString();
        b.device = ControllerJobs::midiModelName(ip->inputName());
        b.channel = lr.channel;
        b.control = name;
        b.on = true;
        const Binding was = m_bindings[role];
        if (was.identity != id)
            m_lastUniverses[role] = kInvalid;
        m_bindings[role] = b;
        out << role;
        if (was.isSet() && was.identity != id)
            say(tr("%1 is %2 (it was on %3, which no longer has it).")
                    .arg(roleName(role), name, was.device.isEmpty() ? was.identity : was.device));
        else
            say(tr("%1 is %2.").arg(roleName(role), name));
    }
    if (!out.isEmpty())
    {
        save();
        rebind();
        if (out.contains(GrandMaster))
            rearmGrandMaster();
        emit changed();
    }
    say(tr("STOP: learn it in All Surfaces ▸ GO, STOP and Hazards (this board has no drawing to say how its stop is guarded)."));
    return out;
}

DeskRecord::JobState DeskRecord::jobState(const Job &job) const
{
    if (isJobLive(job))
        return JobLive;
    ControlMap::Target t;
    if (!ControlMap::consoleJobFromKey(job.job, &t))
        return JobUnknown;
    InputOutputMap *iom = m_doc != nullptr ? m_doc->inputOutputMap() : nullptr;
    if (iom != nullptr)
        for (quint32 u = 0; u < iom->universesCount(); ++u)
            if (!iom->getUniversePassthrough(int(u)) && identityOfUniverse(u) == job.identity)
                return JobOff;
    return linesOf(job.identity).isEmpty() ? JobNotConnected : JobNotPatched;
}

void DeskRecord::showReady()
{
    m_holdJobSeeding = false;
    m_holdLive = false;
    m_showWasReady = true;
    bool changedAny = seedFor(kInvalid, false);
    /* A board seeded before any show was ready (the app's start, a patch read
       first): its keys checked against this show now, as at a first set-up.
       A key this show hears is left off for this show and named; the job
       stays this computer's and comes back in a show where the key is free. */
    InputOutputMap *iom = m_doc != nullptr ? m_doc->inputOutputMap() : nullptr;
    ControlMap *cm = m_doc != nullptr ? m_doc->controlMap() : nullptr;
    SurfaceBoardLog *log = m_doc != nullptr && m_doc->surfaceSetup() != nullptr ? m_doc->surfaceSetup()->boardLog() : nullptr;
    const QList<Job> seeded = m_justSeeded;
    m_justSeeded.clear();
    for (const Job &j : seeded)
    {
        if (iom == nullptr || m_jobs.indexOf(j) < 0)
            continue;       // changed or cleared since: a person's now
        quint32 u = kInvalid;
        for (quint32 x = 0; x < iom->universesCount() && u == kInvalid; ++x)
            if (identityOfUniverse(x) == j.identity)
                u = x;
        if (u == kInvalid)
            continue;
        ControlMap::Target t;
        ControlMap::consoleJobFromKey(j.job, &t);
        QString who;
        if (cm != nullptr)
            for (const ControlMap::Binding &b : cm->bindingsOn(u, j.channel))
                if (b.target != t && who.isEmpty())
                    who = cm->targetName(b.target);
        if (who.isEmpty() && m_takenProvider)
            who = m_takenProvider(u, QList<quint32>() << j.channel).value(j.channel);
        if (who.isEmpty())
            continue;
        m_showTaken.insert(j.identity + QLatin1Char('|') + QString::number(j.channel), who);
        changedAny = true;
        if (log != nullptr)
            log->note(u, tr("%1's %2 is off in this show: the show's %3 listens to it")
                             .arg(j.control, jobName(j.job), who));
    }
    // Live now (the hold over), or off where this show has the key.
    rebind();
    if (changedAny)
        emit changed();
}
