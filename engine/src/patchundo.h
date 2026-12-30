/*
  Q Light Controller Plus - qlcconsole
  patchundo.h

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

#ifndef PATCHUNDO_H
#define PATCHUNDO_H

#include <QObject>
#include "universe.h"
#include "qlcengine_export.h"
#include <QString>
#include <QVariant>
#include <QList>
#include <QMap>
#include <climits>

class InputOutputMap;
class QLCIOPlugin;

/**
 * One step of undo for patching.
 *
 * Patch operations were immediate and permanent: the only way back from a
 * mis-aimed retarget was to remember what it used to be. That is tolerable
 * for one universe and not at all tolerable for a bulk change across sixteen,
 * which is the feature this exists to make safe.
 *
 * Snapshot-and-restore rather than a command hierarchy. A universe's whole
 * patch state is small and completely enumerable -- an input patch, an ordered
 * list of output patches, a feedback patch, each a plugin, a line and a bag of
 * parameters -- so capturing it costs nothing and restoring it needs no
 * hand-written inverse for every operation. Writing one inverse per action
 * (retarget, unpatch, set-parameter, change-profile, and whatever comes next)
 * is where undo implementations usually rot: the inverses drift from the
 * actions and nobody notices until one of them is wrong.
 *
 * Deliberately ONE step deep. Every additional step is a state that might be
 * restored onto a rig which has since changed underneath it, and a stale
 * restore is worse than no restore -- it looks like it worked.
 *
 * Adding and removing universes IS covered, via captureUniverses(): the whole
 * universe list is snapshotted, and undo reconciles it before restoring
 * patches. Two facts make that tractable rather than the project it sounds
 * like. Removal is restricted to the LAST universe
 * (InputOutputMap::removeUniverse refuses anything else, to avoid gaps), so
 * the list only ever grows or shrinks at the end and no id is ever renumbered.
 * And deleting a universe ORPHANS its fixtures rather than destroying them --
 * they keep their universe id and simply lose output -- so restoring the
 * universe under the same id re-adopts them with nothing else to rebuild.
 *
 * What is still not covered: the fixtures themselves, functions, or anything
 * outside the patch. This is patch undo and says so in its name.
 *
 * Restoring is NOT side-effect free: setting a patch closes and reopens plugin
 * lines, so an undo interrupts output on the universes it touches. That is why
 * the action driving it is named for what it does rather than offered as a
 * reflexive Ctrl+Z.
 */
class QLC_ENGINE_EXPORT PatchUndo : public QObject
{
    Q_OBJECT

public:
    PatchUndo(InputOutputMap *ioMap, QObject *parent = 0);
    ~PatchUndo();

    /** One patch: which plugin line, and everything hanging off it. */
    struct Patch
    {
        Patch() : line(0), present(false) {}
        QString plugin;
        quint32 line;
        /** The line's name: which interface or board it is. A line NUMBER
            is only where it was: unplug one box and the next has it. */
        QString uid;
        QString profile;                    //!< input patches only
        QString hidProfile;                 //!< input patches only
        QString usbId;                      //!< input patches only
        quint64 deviceId = 0;               //!< input patches only
        QMap<QString, QVariant> parameters;
        /** False means "there was no patch here", which restores as a clear
            rather than as a patch to an empty plugin. */
        bool present;
        /** An output leg that was pending (its interface away or held): its
            identity, so undo puts it back pending, never as a deleted leg
            (line is invalid then). */
        bool pending = false;
        QLCIOPlugin *pendingPlugin = nullptr;
        QString pendingUid;
        quint32 pendingLine = UINT_MAX;
        QString pendingNetwork;
        bool pendingByNumber = false;
        int holdKind = 0;                   //!< OutputPatch::HoldKind
        QString heldReason;
        QString reconnectHeld;
    };

    /** Everything about one universe that patching can change. */
    struct State
    {
        State() : id(0), passthrough(false) {}
        quint32 id;
        QString name;
        bool passthrough;
        /** The universe's slot (Tour or House): set with the connection pane */
        RigOwner::Owner slotOwner = RigOwner::Tour;
        Patch input;
        QList<Patch> outputs;
        Patch feedback;
        /** Output patches kept offline (a room output whose network is not
            here yet, Universe::offlinePatches()): they are in no live or
            pending leg, so they are held whole and put back exactly. */
        QList<Universe::OfflinePatch> offlineOutputs;
        /** The input and feedback kept for a board that isn't plugged in,
            whole as well (its name, its profile): forgetting them on undo
            lost the board's patch for good (found 2026-12-29). */
        QList<Universe::OfflinePatch> offlineInputs;
        QList<Universe::OfflinePatch> offlineFeedback;
        /** The controller slot, when the input is one */
        QList<Universe::InputSlotDevice> slotDevices;
        QStringList slotRoles;
    };

    /**
     * Remember the current state of these universes.
     *
     * Call BEFORE the change. Replaces whatever was held: one step deep.
     * `summary` is shown to the operator, so it should name the thing being
     * undone ("retarget 16 universes"), not the mechanism.
     */
    void capture(const QList<quint32> &universes, const QString &summary);

    /**
     * Remember every universe -- which ones exist, as well as their patches.
     *
     * Use this for anything that can change the LIST: adding a universe,
     * deleting one. capture() deliberately does not, because restoring a list
     * the operation never touched would undo somebody else's unrelated add.
     */
    void captureUniverses(const QString &summary);

    bool canUndo() const;
    /** What capture() was told it was about to do. Empty if !canUndo(). */
    QString summary() const;

    /** Put it back. Returns false if there was nothing held. */
    bool undo();

    /** Forget the held state -- e.g. after loading a different workspace,
        where restoring it would write one show's patch onto another's. */
    void clear();

signals:
    /** canUndo()/summary() changed; menus should re-read them. */
    void changed();

private:
    State captureOne(quint32 universe) const;
    /** Returns true when it left something for a board that isn't here */
    bool restoreOne(const State &state);
    void restorePending(quint32 universe, int index, const Patch &p);
    /** Each returns true when it left something for a board that isn't
        here, so the caller looks once for one plugged in meanwhile. */
    bool restoreInput(const State &state);
    bool restoreFeedback(const State &state);
    /** Make the universe list match what was held, from the end inwards. */
    void restoreUniverseList();

private:
    InputOutputMap *m_ioMap;
    QList<State> m_held;
    QString m_summary;
    bool m_valid;
    /** True when the held step also describes WHICH universes existed. */
    bool m_holdsUniverseList;
};

#endif
