/*
  Q Light Controller Plus - qlcconsole
  patchundo.cpp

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

#include <QDebug>

#include "patchundo.h"
#include "inputoutputmap.h"
#include "networkroute.h"
#include "outputpatch.h"
#include "inputpatch.h"
#include "universe.h"

PatchUndo::PatchUndo(InputOutputMap *ioMap, QObject *parent)
    : QObject(parent)
    , m_ioMap(ioMap)
    , m_valid(false)
    , m_holdsUniverseList(false)
{
    Q_ASSERT(ioMap != NULL);
}

PatchUndo::~PatchUndo()
{
}

/****************************************************************************
 * Capture
 ****************************************************************************/

namespace
{
bool sameKept(const QList<Universe::OfflinePatch> &a, const QList<Universe::OfflinePatch> &b)
{
    if (a.count() != b.count())
        return false;
    for (int i = 0; i < a.count(); i++)
    {
        const Universe::OfflinePatch &x = a.at(i);
        const Universe::OfflinePatch &y = b.at(i);
        if (x.plugin != y.plugin || x.uid != y.uid || x.line != y.line || x.profile != y.profile
            || x.hidProfile != y.hidProfile || x.network != y.network || x.params != y.params)
            return false;
    }
    return true;
}

bool sameSlot(const QList<Universe::InputSlotDevice> &a, const QList<Universe::InputSlotDevice> &b)
{
    if (a.count() != b.count())
        return false;
    for (int i = 0; i < a.count(); i++)
    {
        const Universe::InputSlotDevice &x = a.at(i);
        const Universe::InputSlotDevice &y = b.at(i);
        if (x.plugin != y.plugin || x.uid != y.uid || x.anyGamepad != y.anyGamepad
            || x.profile != y.profile || x.hidProfile != y.hidProfile || x.params != y.params)
            return false;
    }
    return true;
}

bool samePatch(const PatchUndo::Patch &a, const PatchUndo::Patch &b)
{
    return a.present == b.present
           && (a.present == false
               || (a.plugin == b.plugin && a.line == b.line && a.uid == b.uid && a.profile == b.profile
                   && a.hidProfile == b.hidProfile && a.deviceId == b.deviceId && a.parameters == b.parameters));
}

/** The line @a p's interface or board is on now: its own number while that
 *  still names it, else wherever its name is, -1 when it isn't here. Never
 *  the number alone: unplug one box and another has it, and an undo that
 *  opened that one looked as if it had worked. */
int lineNow(const QStringList &lines, const PatchUndo::Patch &p)
{
    if (p.uid.isEmpty() || p.uid == KOutputNone || p.uid == KInputNone)
        return p.line == QLCIOPlugin::invalidLine() ? -1 : int(p.line);
    if (p.line < quint32(lines.count()) && lines.at(int(p.line)) == p.uid)
        return int(p.line);
    return lines.indexOf(p.uid);
}

/** @a p as the show keeps a patch whose board isn't here */
Universe::OfflinePatch keptPatch(const PatchUndo::Patch &p, Universe::PatchTagType tag)
{
    Universe::OfflinePatch rec;
    rec.tag = tag;
    rec.plugin = p.plugin;
    rec.uid = p.uid;
    rec.line = p.line;
    rec.profile = p.profile == KInputNone ? QString() : p.profile;
    rec.hidProfile = p.hidProfile;
    rec.usbId = p.usbId;
    rec.network = NetworkRoute::networkForLine(p.uid);
    rec.params = p.parameters;
    return rec;
}
} // namespace

PatchUndo::State PatchUndo::captureOne(quint32 universe) const
{
    State st;
    st.id = universe;

    Universe *uni = m_ioMap->universe(universe);
    if (uni != NULL)
    {
        st.name = uni->name();
        st.passthrough = uni->passthrough();
        st.slotOwner = uni->slotOwner();
        foreach (const Universe::OfflinePatch &kept, uni->offlinePatches())
        {
            if (kept.tag == Universe::OutputPatchTag)
                st.offlineOutputs << kept;
            else if (kept.tag == Universe::InputPatchTag)
                st.offlineInputs << kept;
            else if (kept.tag == Universe::FeedbackPatchTag)
                st.offlineFeedback << kept;
        }
        st.slotDevices = uni->inputSlot();
        st.slotRoles = uni->inputSlotRoles();
    }

    InputPatch *ip = m_ioMap->inputPatch(universe);
    if (ip != NULL && ip->plugin() != NULL)
    {
        st.input.present = true;
        st.input.plugin = ip->pluginName();
        st.input.line = ip->input();
        st.input.uid = ip->inputUID().isEmpty() ? ip->inputName() : ip->inputUID();
        st.input.profile = ip->profileName();
        st.input.hidProfile = ip->hidProfileName();
        st.input.usbId = ip->usbId();
        st.input.deviceId = ip->deviceId();
        st.input.parameters = ip->getPluginParameters();
        // The slot's entry for it, with what was set on it since it was picked.
        const int live = uni != NULL ? uni->inputSlotLive() : -1;
        if (live >= 0 && live < st.slotDevices.count() && ip->isPatched())
        {
            Universe::InputSlotDevice &d = st.slotDevices[live];
            d.profile = st.input.profile == KInputNone ? QString() : st.input.profile;
            d.hidProfile = st.input.hidProfile;
            d.params = st.input.parameters;
            d.line = st.input.line;
        }
    }

    for (int i = 0; i < m_ioMap->outputPatchesCount(universe); i++)
    {
        OutputPatch *op = m_ioMap->outputPatch(universe, i);
        if (op == NULL || op->plugin() == NULL)
            continue;
        Patch p;
        p.present = true;
        p.plugin = op->pluginName();
        p.line = op->output();
        p.uid = op->outputName();
        p.parameters = op->getPluginParameters();
        if (op->isPending())
        {
            p.pending = true;
            p.pendingPlugin = op->plugin();
            p.pendingUid = op->pendingUid();
            p.pendingLine = op->pendingLine();
            p.pendingNetwork = op->pendingNetwork();
            p.pendingByNumber = op->pendingByNumber();
            p.holdKind = int(op->holdKind());
            p.heldReason = op->heldReason();
            p.reconnectHeld = op->reconnectHeld();
        }
        st.outputs << p;
    }

    OutputPatch *fb = m_ioMap->feedbackPatch(universe);
    if (fb != NULL && fb->plugin() != NULL)
    {
        st.feedback.present = true;
        st.feedback.plugin = fb->pluginName();
        st.feedback.line = fb->output();
        st.feedback.uid = fb->outputName();
        st.feedback.parameters = fb->getPluginParameters();
    }

    return st;
}

void PatchUndo::capture(const QList<quint32> &universes, const QString &summary)
{
    m_held.clear();
    /* Duplicates would restore the same universe twice -- harmless but
       wasteful, and it makes the held list lie about how much was touched. */
    QList<quint32> seen;
    foreach (quint32 u, universes)
    {
        if (seen.contains(u))
            continue;
        seen << u;
        if (m_ioMap->universe(u) == NULL)
            continue;
        m_held << captureOne(u);
    }

    m_summary = summary;
    m_holdsUniverseList = false;
    m_valid = (m_held.isEmpty() == false);
    emit changed();
}

void PatchUndo::captureUniverses(const QString &summary)
{
    QList<quint32> all;
    foreach (Universe *uni, m_ioMap->universes())
    {
        if (uni != NULL)
            all << uni->id();
    }

    capture(all, summary);
    /* Set after capture(), which clears it: this is the flag that tells undo()
       to reconcile the LIST as well as the patches. */
    m_holdsUniverseList = true;
    /* An empty workspace is still a state worth restoring to -- undoing "add
       the first universe" has to be able to get back to none. */
    m_valid = true;
    emit changed();
}

/****************************************************************************
 * Restore
 ****************************************************************************/

bool PatchUndo::restoreOne(const State &st)
{
    /* --- Output patches ---------------------------------------------------

       Order matters twice over, and each leg is restored in one step.

       First, trim surplus patches from the END. Removing index 0 first
       shuffles every later patch down, so each subsequent removal takes the
       wrong one.

       Then re-point and re-parameterise, in index order, so a universe
       fanned out to several nodes gets each leg back on its own node rather
       than in some other arrangement of the same set. Each leg goes back
       with ALL its parameters at once (review 21): on its line still, by
       OutputPatch::replacePluginParameters() -- one closing frame, to the
       target it has now, then the captured one -- or onto another line by
       setOutputPatch(..., parameters), opened aimed. Clearing everything
       first and setting each parameter after (as this did) put the line on
       the plugin's default target -- broadcast, Port-Address 0 -- between
       the two, and the first parameter set was a retarget whose closing
       frame went there. A parameter the undone operation ADDED is cleared
       by the same call (the captured map is the whole of what it had). */
    for (int i = m_ioMap->outputPatchesCount(st.id) - 1; i >= st.outputs.count(); i--)
        m_ioMap->setOutputPatch(st.id, QString(), QString(), 0, false, i);

    for (int i = 0; i < st.outputs.count(); i++)
    {
        const Patch &p = st.outputs.at(i);
        OutputPatch *op = m_ioMap->outputPatch(st.id, i);
        if (p.pending)
        {
            restorePending(st.id, i, p);
            continue;
        }
        /* The interface it was, wherever its line is now; one that has been
           unplugged since goes back waiting for it (setOutputPatch() keeps a
           name it can't find pending), never onto whatever has its number. */
        QLCIOPlugin *plugin = m_ioMap->pluginNamed(p.plugin);
        const int found = plugin != NULL ? lineNow(plugin->outputs(), p) : int(p.line);
        const quint32 line = found >= 0 ? quint32(found) : p.line;
        const bool sameLine = found >= 0 && op != NULL && op->isPatched()
                              && op->pluginName() == p.plugin && op->output() == line;
        if (sameLine == false
            && m_ioMap->setOutputPatch(st.id, p.plugin, found >= 0 ? QString() : p.uid, line, false, i,
                                       p.parameters) == false)
        {
            // Refused (N1, F4) or not opened: whatever it is on is left as it is.
            op = m_ioMap->outputPatch(st.id, i);
            if (op == NULL || op->pluginName() != p.plugin || op->output() != line)
                continue;
        }

        op = m_ioMap->outputPatch(st.id, i);
        if (op != NULL && op->plugin() != NULL && op->pluginName() == p.plugin)
            op->replacePluginParameters(p.parameters);
    }

    /* --- Outputs kept offline: exactly as held. Putting a live leg back
       (above) never touches them, and the change undone may have dropped or
       added some. */
    if (Universe *uni = m_ioMap->universe(st.id))
    {
        uni->clearOfflinePatches(Universe::OutputPatchTag);
        foreach (const Universe::OfflinePatch &kept, st.offlineOutputs)
            uni->addOfflinePatch(kept);
    }

    /* --- Input and feedback ----------------------------------------------- */
    const bool inputKept = restoreInput(st);
    const bool feedbackKept = restoreFeedback(st);
    return inputKept || feedbackKept;
}

bool PatchUndo::restoreInput(const State &st)
{
    Universe *uni = m_ioMap->universe(st.id);
    if (uni == NULL)
        return false;
    /* Left alone when the change never touched it: putting it back closes
       and reopens the board, and on one that isn't plugged in it used to
       forget the patch altogether. */
    const State now = captureOne(st.id);
    if (samePatch(st.input, now.input) && sameKept(st.offlineInputs, now.offlineInputs)
        && sameSlot(st.slotDevices, now.slotDevices) && st.slotRoles == now.slotRoles)
        return false;

    QList<Universe::OfflinePatch> kept = st.offlineInputs;
    if (st.slotDevices.isEmpty() == false)
    {
        /* A controller slot picks its device itself: the first one here, as
           it always does. */
        uni->clearOfflinePatches(Universe::InputPatchTag);
        foreach (const Universe::OfflinePatch &rec, kept)
            uni->addOfflinePatch(rec);
        m_ioMap->setInputSlot(st.id, st.slotDevices, st.slotRoles);
    }
    else if (st.input.present)
    {
        QLCIOPlugin *plugin = m_ioMap->pluginNamed(st.input.plugin);
        int line = -1;
        if (plugin != NULL)
        {
            const QStringList lines = plugin->inputs();
            // The very device, where the plugin can tell two of a name apart.
            for (int l = 0; l < lines.count() && line < 0 && st.input.deviceId != 0; l++)
                if (plugin->inputDeviceId(quint32(l)) == st.input.deviceId)
                    line = l;
            if (line < 0)
                line = lineNow(lines, st.input);
        }
        if (line >= 0)
            m_ioMap->setInputPatch(st.id, st.input.plugin, QString(), quint32(line), st.input.profile);
        else
        {
            // Unplugged since: kept, and back when the board is.
            m_ioMap->setInputPatch(st.id, QString(), QString(), 0);
            kept.prepend(keptPatch(st.input, Universe::InputPatchTag));
        }
    }
    else
    {
        /* An empty plugin name is how this map clears a patch. */
        m_ioMap->setInputPatch(st.id, QString(), QString(), 0);
    }

    // What was set on it: the whole of it, so nothing the change added stays.
    InputPatch *ip = m_ioMap->inputPatch(st.id);
    if (st.input.present && ip != NULL && ip->isPatched() && ip->pluginName() == st.input.plugin
        && (st.input.uid.isEmpty() || ip->inputUID() == st.input.uid || ip->inputName() == st.input.uid))
    {
        // "None" chosen for a board the app has a profile for stays chosen.
        if (ip->profileName() != st.input.profile)
            m_ioMap->setInputProfile(st.id, st.input.profile);
        ip->setHidProfileName(st.input.hidProfile);
        foreach (const QString &key, ip->getPluginParameters().keys())
            if (st.input.parameters.contains(key) == false)
                ip->unsetPluginParameter(key);
        QMapIterator<QString, QVariant> it(st.input.parameters);
        while (it.hasNext())
        {
            it.next();
            ip->setPluginParameter(it.key(), it.value());
        }
    }

    if (st.slotDevices.isEmpty())
    {
        uni->clearOfflinePatches(Universe::InputPatchTag);
        foreach (const Universe::OfflinePatch &rec, kept)
            uni->addOfflinePatch(rec);
    }
    return kept.isEmpty() == false;
}

bool PatchUndo::restoreFeedback(const State &st)
{
    Universe *uni = m_ioMap->universe(st.id);
    if (uni == NULL)
        return false;
    const State now = captureOne(st.id);
    if (samePatch(st.feedback, now.feedback) && sameKept(st.offlineFeedback, now.offlineFeedback))
        return false;

    QList<Universe::OfflinePatch> kept = st.offlineFeedback;
    if (st.feedback.present)
    {
        QLCIOPlugin *plugin = m_ioMap->pluginNamed(st.feedback.plugin);
        const int line = plugin != NULL ? lineNow(plugin->outputs(), st.feedback) : -1;
        OutputPatch *fb = m_ioMap->feedbackPatch(st.id);
        if (line < 0)
        {
            m_ioMap->setOutputPatch(st.id, QString(), QString(), 0, true, 0);
            kept.prepend(keptPatch(st.feedback, Universe::FeedbackPatchTag));
        }
        // As an output leg: on its line still, only its parameters, in one step.
        else if (fb == NULL || fb->isPatched() == false || fb->pluginName() != st.feedback.plugin
                 || fb->output() != quint32(line))
            m_ioMap->setOutputPatch(st.id, st.feedback.plugin, QString(), quint32(line), true, 0);
        fb = m_ioMap->feedbackPatch(st.id);
        if (line >= 0 && fb != NULL)
            fb->replacePluginParameters(st.feedback.parameters);
    }
    else
    {
        m_ioMap->setOutputPatch(st.id, QString(), QString(), 0, true, 0);
    }

    uni->clearOfflinePatches(Universe::FeedbackPatchTag);
    foreach (const Universe::OfflinePatch &rec, kept)
        uni->addOfflinePatch(rec);
    return kept.isEmpty() == false;
}

/** A leg that was pending goes back pending, with its identity -- not through
 *  setOutputPatch() on an invalid line, which deletes it. */
void PatchUndo::restorePending(quint32 universe, int index, const Patch &p)
{
    Universe *uni = m_ioMap->universe(universe);
    if (uni == NULL || p.pendingPlugin == NULL)
        return;
    OutputPatch *op = m_ioMap->outputPatch(universe, index);
    const bool same = op != NULL && op->isPending() && op->plugin() == p.pendingPlugin
                      && op->pendingUid() == p.pendingUid && op->pendingLine() == p.pendingLine
                      && op->pendingNetwork() == p.pendingNetwork
                      && op->pendingByNumber() == p.pendingByNumber;
    if (same == false
        && uni->setOutputPatchPending(p.pendingPlugin, p.pendingUid, index, p.pendingLine,
                                      p.pendingNetwork, p.pendingByNumber) == false)
        return;
    op = m_ioMap->outputPatch(universe, index);
    if (op == NULL)
        return;
    op->markHold(OutputPatch::HoldKind(p.holdKind), p.reconnectHeld);
    op->setHeldReason(p.heldReason);
    op->replacePluginParameters(p.parameters);
}

/** Make the universe list match what was held.
 *
 *  Only ever at the end, in both directions, because that is the only place
 *  InputOutputMap will change it: removeUniverse() refuses anything but the
 *  last entry rather than leave a gap in the numbering. That restriction is
 *  what makes this safe -- no id is ever renumbered, so a restored universe
 *  reclaims exactly the id its fixtures still reference.
 */
void PatchUndo::restoreUniverseList()
{
    /* Too many now: drop from the end until the count matches. */
    while (quint32(m_ioMap->universesCount()) > quint32(m_held.count()))
    {
        const int last = m_ioMap->universesCount() - 1;
        if (m_ioMap->removeUniverse(last) == false)
        {
            qWarning() << Q_FUNC_INFO << "could not remove universe" << last
                       << "-- stopping rather than looping";
            break;
        }
    }

    /* Too few: add back, in the order they were held, so ids land where they
       were. addUniverse() takes the id explicitly for exactly this. */
    for (int i = m_ioMap->universesCount(); i < m_held.count(); i++)
    {
        if (m_ioMap->addUniverse(m_held.at(i).id) == false)
        {
            qWarning() << Q_FUNC_INFO << "could not restore universe"
                       << m_held.at(i).id;
            break;
        }
    }
}

bool PatchUndo::undo()
{
    if (m_valid == false)
        return false;

    if (m_holdsUniverseList)
        restoreUniverseList();

    bool kept = false;
    foreach (const State &st, m_held)
    {
        Universe *uni = m_ioMap->universe(st.id);
        if (uni == NULL)
        {
            /* Either the universe was deleted after the capture and this step
               does not hold the list (a patch-only capture cannot honestly
               recreate it), or restoring the list failed above. Skipping is
               better than inventing it back with no record of what it was;
               the rest of the step still restores. */
            qWarning() << Q_FUNC_INFO << "universe" << st.id
                       << "no longer exists; skipping its patch restore";
            continue;
        }

        /* Name and passthrough only when this step owns the list. A patch-only
           capture must not quietly revert a rename somebody made in between --
           it never claimed to be holding that. */
        if (m_holdsUniverseList)
        {
            uni->setName(st.name);
            uni->setPassthrough(st.passthrough);
        }

        uni->setSlotOwner(st.slotOwner);
        kept = restoreOne(st) || kept;
    }

    /* A board kept as away when the step was taken may be plugged in by
       now: looked for as it is when one appears, by its name. */
    if (kept)
    {
        m_ioMap->retryOfflinePatches();
        emit m_ioMap->offlinePatchesChanged();
    }

    clear();
    return true;
}

void PatchUndo::clear()
{
    m_held.clear();
    m_summary.clear();
    m_valid = false;
    m_holdsUniverseList = false;
    emit changed();
}

bool PatchUndo::canUndo() const
{
    return m_valid;
}

QString PatchUndo::summary() const
{
    return m_valid ? m_summary : QString();
}
