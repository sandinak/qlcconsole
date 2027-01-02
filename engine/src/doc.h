/*
  Q Light Controller Plus
  doc.h

  Copyright (c) Heikki Junnila
                Massimo Callegari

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

#ifndef DOC_H
#define DOC_H

#include <climits>
#include <QObject>
#include <QDateTime>
#include <atomic>
#include "qlcengine_export.h"
#include <QTimer>
#include <QList>
#include <QFile>
#include <QMap>
#include <QSet>
#include <QColor>

#include <functional>

#include "qlcfixturedefcache.h"
#include "qlcmodifierscache.h"
#include "inputoutputmap.h"
#include "ioplugincache.h"
#include "channelsgroup.h"
#include "fixturegroup.h"
#include "qlcclipboard.h"
#include "mastertimer.h"
#include "qlcpalette.h"
#include "scenevalue.h"
#include "function.h"
#include "fixture.h"

class AudioCapture;
class RGBScriptsCache;
class AudioPluginCache;
class MonitorProperties;
class SpeedMasters;
class PowerDistribution;
class NetworkTopology;
class TimecodeSource;
class CaptureManager;
class ProgrammerFlasher;
class ProgrammerController;
class LastLookEffect;
class EffectScriptRunner;
class ShowEmbedding;

/** @addtogroup engine Engine
 * @{
 */

#define KXMLQLCEngine QStringLiteral("Engine")
#define KXMLQLCStagedFixtures QStringLiteral("StagedFixtures")
#define KXMLQLCStartupFunction QStringLiteral("Autostart")
#define KXMLQLCNextFixtureGroup QStringLiteral("NextFixtureGroup")
#define KXMLQLCNextFixture QStringLiteral("NextFixture")

class QLC_ENGINE_EXPORT Doc final : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY(Doc)

    /*********************************************************************
     * Initialization
     *********************************************************************/
public:
    /**
     * Create a new Doc instance for the given parent.
     *
     * @param parent The parent object who owns the Doc instance
     * @param outputUniverses Number of output (DMX) universes
     * @param inputUniverses Number of input universes
     */
    Doc(QObject* parent, int universes = 4);

    /** Destructor */
    ~Doc();

    /** Remove all functions and fixtures from the doc, signalling each removal. */
    void clearContents();

    /**
     * Set the current workspace absolute path. To be used when local files need
     * to be loaded even if the workspace file has been moved
     */
    void setWorkspacePath(QString path);

    /** Retrieve the current workspace absolute path */
    QString workspacePath() const;

    /** If filePath is in the workspace directory or in one of its subdirectories,
     *  return path relative to the workspace directory.
     *  Otherwise return absolute path.
     *
     *  Purpose: saving components of the workspace file (audio, icons,...)
     */
    QString normalizeComponentPath(const QString& filePath) const;

    /** Keep a picture the show uses with the show: a file outside the
     *  workspace directory is copied into its @p subdir ("images/") and the
     *  copy's absolute path returned, so normalizeComponentPath() saves it
     *  relative. A file already there or that is no picture, an unsaved show
     *  or a failed copy returns @p filePath unchanged. A different file of
     *  the same name gets "-2", "-3"... rather than overwriting.
     *
     *  Purpose: a show that opens without reaching into ~/Downloads (which
     *  macOS asks about) and that works on another computer. */
    QString keepWithShow(const QString& filePath,
                         const QString& subdir = QStringLiteral("images")) const;

    /** While set, normalizeComponentPath() names each of these files
     *  (absolute path -> path relative to the folder the show is written
     *  to) by its key's value: a copy of the show written elsewhere
     *  (Collect for Transfer) names the copies of its pictures that go
     *  beside it, not the originals. keepWithShow() leaves them where they
     *  are. Cleared with an empty map. */
    void setComponentPathOverrides(const QMap<QString, QString> &overrides);

    /** True when setComponentPathOverrides() names @p absolutePath */
    bool hasComponentPathOverride(const QString &absolutePath) const;

    /** If filePath is relative path, it is resolved relative to the workspace
     *  directory (absolute path is returned).
     *  If filePath is absolute, it is returned unchanged (symlinks and .. are resolved).
     *
     *  Purpose: saving components of the workspace file (audio, icons,...)
     */
    QString denormalizeComponentPath(const QString& filePath) const;

private:
    QString m_workspacePath;
    QMap<QString, QString> m_componentPathOverrides;

    /*********************************************************************
     * Trust
     *********************************************************************/
public:
    /** Mark the show as having come in over web access (RC8): its Scripts
     *  never run programs, whatever "Allow scripts to run programs" says.
     *  clearContents() clears it. */
    void setLoadedFromWeb(bool fromWeb) { m_loadedFromWeb.store(fromWeb); }
    bool loadedFromWeb() const { return m_loadedFromWeb.load(); }

private:
    std::atomic<bool> m_loadedFromWeb { false };

signals:
    /** Something the show asked for was refused (a Script's systemcommand
     *  while running programs is off): @a message says what, for the footer.
     *  May be emitted from the MasterTimer thread. */
    void showActionRefused(const QString &message);

signals:
    /** Emitted when clearContents() is called, before actually doing anything. */
    void clearing();

    /** Emitted when clearContents() has finished. */
    void cleared();

    /** Emitted when the document is being loaded, before actually doing anything. */
    void loading();

    /** Emitted when the document has been completely loaded. */
    void loaded();

    /** Emitted periodically while loadXML() walks the workspace so the UI can
        show what it's chewing on. @a stage is a translatable description of the
        element class being read, @a count how many of them are done so far.
        The total isn't known until the file has been parsed, so this drives a
        busy indicator with text rather than a percentage. */
    void loadProgress(const QString &stage, int count);

    /*********************************************************************
     * Engine components
     *********************************************************************/
public:
    /** Get the fixture definition cache object */
    QLCFixtureDefCache *fixtureDefCache() const;

    /** Set the fixure definition cache reference. This is useful
     *  to share a cache between different Docs.
     *  Note: deletion of an existing cache must be performed before calling
     *        this method, otherwise it creates a memory leak */
    void setFixtureDefinitionCache(QLCFixtureDefCache *cache);

    /** Get the channel modifiers cache object */
    QLCModifiersCache *modifiersCache() const;

    /** Get the RGB scripts cache object */
    RGBScriptsCache *rgbScriptsCache() const;

    /** Get the I/O plugin cache object */
    IOPluginCache *ioPluginCache() const;

    /** Get the audio decoder plugin cache object */
    AudioPluginCache *audioPluginCache() const;

    /** Get the DMX output map object */
    InputOutputMap *inputOutputMap() const;

    /** Get the MasterTimer object that runs the show */
    MasterTimer *masterTimer() const;

    /** Get the CaptureManager that records DMX overrides for live-edit */
    CaptureManager *captureManager() const;

    /** Get the audio input capture object. Asked for by the window and, for an
     *  Audio Spectrum matrix, by the output timer. */
    QSharedPointer<AudioCapture> audioInputCapture() const;

    /** The audio capture if there is one: never makes one, as
     *  audioInputCapture() does */
    QSharedPointer<AudioCapture> existingAudioInputCapture() const;

    /** Destroy a previously created audio capture instance */
    void destroyAudioCapture();

    /** The audio input chosen in Settings, its rate or its channels changed:
     *  whatever listens (the beat, timecode, effects, audio triggers) goes on
     *  with the new one */
    void restartAudioCapture();

signals:
    /** The audio input was changed (restartAudioCapture()): whoever listened
     *  to the last one listens to the new one from here */
    void audioCaptureRestarted();

private:
    QLCFixtureDefCache *m_fixtureDefCache;
    QLCModifiersCache *m_modifiersCache;
    RGBScriptsCache *m_rgbScriptsCache;
    IOPluginCache *m_ioPluginCache;
    AudioPluginCache *m_audioPluginCache;
    MasterTimer *m_masterTimer;
    CaptureManager *m_captureManager;
    InputOutputMap *m_ioMap;
    mutable QMutex m_inputCaptureMutex;
    mutable QSharedPointer<AudioCapture> m_inputCapture;    //!< under m_inputCaptureMutex
    MonitorProperties *m_monitorProps;
    PowerDistribution *m_powerDist;
    SpeedMasters *m_speedMasters;
    class ShowControl *m_showControl;
    class ShowTreeController *m_showTree = nullptr;
    class PaletteOps *m_paletteOps = nullptr;
    class ChangeJournal *m_changeJournal = nullptr;
    class PowerLimiter *m_powerLimiter = nullptr;
    class GroupMasters *m_groupMasters = nullptr;
    class ShutterAutoOpen *m_shutterAutoOpen = nullptr;
    class ShowWebAccess *m_webAccess = nullptr;
    class ControlMap *m_controlMap = nullptr;
    class DeskRecord *m_deskRecord = nullptr;
    class SurfaceSetup *m_surfaceSetup = nullptr;
    class ShowOperate *m_operate = nullptr;
    class HitButtons *m_hitButtons = nullptr;
    class CrewCalls *m_crewCalls = nullptr;
    class LiveInputs *m_liveInputs = nullptr;
    class ReadyCheck *m_readyCheck = nullptr;
    class StageMachines *m_stageMachines = nullptr;
    class TeachingSettings *m_teaching = nullptr;
    class ShowReview *m_showReview = nullptr;
    class GoLog *m_goLog = nullptr;
    class OutputRuleKeeper *m_outputRuleKeeper = nullptr;
    class TestChannels *m_testChannels = nullptr;
    NetworkTopology *m_networkTopology;
    TimecodeSource *m_timecodeSource;
    class TimecodeCues *m_timecodeCues = nullptr;
    class TimelineCues *m_timelineCues = nullptr;

    /*********************************************************************
     * Main operating mode
     *********************************************************************/
public:
    enum Mode
    {
        Design  = 0, //! Editing allowed
        Operate = 1  //! Running allowed, editing disabled
    };

    /** Change the main operating mode. See enum Mode for more information. */
    void setMode(Mode mode);

    /** Get the main operating mode. See enum Mode for more information. */
    Mode mode() const;

    /**
     * Rehearsal mode (docs/design/REHEARSAL_MODE.md B): the show runs as in
     * Operate -- mode() is Operate, so everything that asks "does the show
     * run?" says yes -- with the show-content lock off. Only the lock
     * checks (editing, Stop twice, the Operate double-click, the PIN to
     * leave) ask isRehearsalMode(). On: Operate with the lock off; off: to
     * plain Operate. setMode() (to Design or to Operate) clears it. Never
     * saved in the show.
     */
    void setRehearsalMode(bool on);
    bool isRehearsalMode() const { return m_rehearsalMode; }
    /** Operate, locked: the show runs and isn't to be edited */
    bool isLocked() const { return m_mode == Operate && !m_rehearsalMode; }
    /** The last Rehearsal mode session of this run of the app: when it
     *  began and ended (an invalid end: it runs now; an invalid start:
     *  none yet). The notes list's "This rehearsal" reads it. Not saved. */
    QDateTime rehearsalStarted() const { return m_rehearsalFrom; }
    QDateTime rehearsalEnded() const { return m_rehearsalTo; }

    /**
     * Enable/disable kiosk mode. This doesn't do practically anything by itself.
     * It's mostly a convenient helper for engine components to detect if kiosk
     * mode is on.
     */
    void setKiosk(bool kiosk);

    /** Check, if kiosk mode is enabled or not. */
    bool isKiosk() const;

signals:
    /** Tells that the current operating mode has changed */
    void modeChanged(Doc::Mode mode);
    /** Rehearsal mode went on or off (after modeChanged, when both change) */
    void rehearsalModeChanged(bool on);

protected:
    Mode m_mode;
    bool m_kiosk;
    bool m_rehearsalMode = false;
    QDateTime m_rehearsalFrom;
    QDateTime m_rehearsalTo;
    void applyMode(Mode mode, bool rehearsal);

    /*********************************************************************
     * Modified status
     *********************************************************************/
public:
    enum LoadStatus
    {
        Cleared = 0,
        Loading,
        Loaded
    };

    /** Get the current Doc load status */
    LoadStatus loadStatus() const;

    /** Check, whether Doc has been modified (and is in need of saving) */
    bool isModified() const;

    /** Set Doc into modified state (i.e. it is in need of saving) */
    void setModified();

    /** Reset Doc's modified state (i.e. it is no longer in need of saving) */
    void resetModified();

    /** While one lives, what this Doc's own thread does to it is no change to
     *  save: functions and palettes made only to show something (the Show
     *  Tree's Try), which saveXML() leaves out. */
    class NothingToSave;

signals:
    /** Signal that this Doc has been modified (or unmodified) */
    void modified(bool state);
    void needAutosave();

protected:
    /** The current Doc load status */
    LoadStatus m_loadStatus;
    bool m_modified;
    int m_nothingToSave = 0;        //!< NothingToSave: of the Doc's thread alone
    QTimer m_autosaveTimer;

    /*********************************************************************
     * Clipboard
     *********************************************************************/
public:
    /** Get a reference to QLC+ global clipboard*/
    QLCClipboard *clipboard();

private:
    QLCClipboard *m_clipboard;

    /*********************************************************************
     * Programmer selection
     *
     * A global, ordered set of fixture ids that "selected for editing"
     * VC widgets target. Set by SelectFixtures-mode VCButtons; read by
     * Parameter-mode VCSliders and similar widgets that resolve their
     * write target against the current selection rather than a static
     * channel list.
     *
     * The selection is intentionally engine-level so any layer (VC,
     * QML UI, web access, scripts) can participate.
     *********************************************************************/
public:
    /** Current programmer selection in selection-order. */
    QList<quint32> programmerSelection() const;

    /** Replace the selection wholesale. */
    void setProgrammerSelection(const QList<quint32>& fixtureIds);

    /** Append fixtures not already selected. Order is preserved. */
    void addToProgrammerSelection(const QList<quint32>& fixtureIds);

    /** Remove the given fixtures from the selection (no-op for absent). */
    void removeFromProgrammerSelection(const QList<quint32>& fixtureIds);

    /** Toggle each given fixture's membership. */
    void toggleInProgrammerSelection(const QList<quint32>& fixtureIds);

    /** Clear the selection. */
    void clearProgrammerSelection();

    /** Constant-time membership check. */
    bool isInProgrammerSelection(quint32 fixtureId) const;

    /** True if every given id is currently selected. Used by
        SelectFixtures-mode buttons to decide their checked state. */
    bool allInProgrammerSelection(const QList<quint32>& fixtureIds) const;

    /**
     * Programmer-side composite color tracked across R/G/B/W slider
     * moves. Lets fixtures with a Color (wheel) channel but no RGB
     * channels still follow what the RGB sliders are asking for —
     * VCSlider::writeDMXParameter does the nearest-preset lookup.
     */
    QColor programmerColor() const;
    /** Update one component (Red/Green/Blue/White) of the programmer
        color. White is stored in the alpha channel for compactness. */
    void setProgrammerColorComponent(int qlcPrimaryColour, uchar value);

    /*********************************************************************
     * Programmer Values (asserted-by-the-programmer fixture-channel map)
     *
     * Every Parameter-mode write records its (fixture, channel, value)
     * here. Save Programmer reads from this to build a Scene; Clear
     * empties it. The map IS the dirty state — empty == clean.
     *********************************************************************/
public:
    /** Record one programmer-asserted channel value. Triggers
        programmerDirtyChanged(true) on the first non-empty write. */
    void setProgrammerValue(quint32 fixtureId, quint32 channel, uchar value);

    /** Drop all programmer values. Triggers programmerDirtyChanged(false). */
    void clearProgrammerValues();

    /** True iff at least one programmer value is currently held. */
    bool isProgrammerDirty() const;

    /** Snapshot the current programmer values into a brand-new Scene
        with the given name. Returns the new function id, or
        Function::invalidId() on failure. Caller should clear values
        afterward (this method does NOT clear, so callers can sequence
        the dialog/cancel/etc. however they want). */
    quint32 saveProgrammerAsScene(const QString &name);

    /*********************************************************************
     * Smart-save bucketing: classify non-routed programmer values into
     * (fixture group, role category) buckets so Save can land them in
     * sensibly-named scenes filed under category folders.
     *********************************************************************/
    enum SaveCategory {
        SaveCatPosition = 0,   // Pan, Tilt (and their fine bytes)
        SaveCatColor,          // R/G/B/W/Amber/UV/Cyan/Magenta/Yellow + Colour wheel
        SaveCatSpecial,        // Gobo, Shutter, Beam, Effect, Speed, Prism, Maintenance
        SaveCatIntensity,      // Dimmer / Intensity (no specific colour)
        SaveCatUnknown         // anything that doesn't fit above
    };
    Q_ENUM(SaveCategory)

    /** Container for one Save proposal — a single new Scene to be
        created from a (fixture-group, category) slice of the
        programmer values. Names + path are pre-filled with sensible
        defaults; the Save dialog lets the user edit them. */
    struct SaveBucket
    {
        SaveCategory category = SaveCatUnknown;
        quint32 fixtureGroupId = (quint32)~0;       // invalidId if no group fits
        QString groupName;                           // for default naming/path
        QString defaultName;
        QString defaultPath;
        QHash<quint32, QHash<quint32, uchar>> values;
    };

    /** Group the current programmer values by category and return a
        Save proposal per bucket. Read-only — does not modify Doc state.
        Default grouping is "most inclusive": per category, all the
        edited fixtures collapse into the single largest fixture group
        that contains every one of them. If no single group covers them
        all, they fall back to one bucket per smallest-containing-group.
        The UI can split an inclusive bucket via splitBucketByGroup(). */
    QList<SaveBucket> proposedSaveBuckets() const;

    /** Split one (typically inclusive) bucket into sub-buckets, one per
        smallest fixture group containing each of the bucket's fixtures.
        Lets the Save dialog offer "save per contributing group" instead
        of a single inclusive scene. Names/paths are regenerated. */
    QList<SaveBucket> splitBucketByGroup(const SaveBucket &bucket) const;

    /** Persist a SaveBucket as a new Scene with the given (possibly
        user-edited) name and path. Returns the new function id, or
        invalidId on failure. */
    quint32 saveBucketAsScene(const SaveBucket &bucket,
                              const QString &name,
                              const QString &path);

    /** Persist a SaveBucket as a *dynamic group Scene*: builds a
        QLCPalette from the bucket (type derived from its category) and
        a Scene that references the palette + the bucket's fixture group,
        so the look follows group membership at run time. Channels the
        palette can't drive (e.g. a colour-wheel fixture under a Color
        palette) are baked per-fixture into the same Scene as a fallback.
        Requires bucket.fixtureGroupId to be a real group. Returns the
        new function id, or invalidId on failure (caller may then fall
        back to the static saveBucketAsScene). */
    quint32 saveBucketAsGroupScene(const SaveBucket &bucket,
                                   const QString &name,
                                   const QString &path);

    /**
     * Generate a unique name for a copy of @p src by bumping the
     * rightmost numeric segment of its current name (preserving
     * zero-padding) and checking for collisions against other
     * functions in the same Path. Falls back to appending " N" if no
     * numeric pattern is detected. Pattern-agnostic — works for
     * "Verse 1" → "Verse 2", "01-01.02-Reville" → "01-01.03-Reville",
     * and arbitrary names with embedded numbers.
     */
    QString nextDuplicateName(const Function *src) const;

    /** Function Manager ▸ Clone and every Duplicate (UX-69: a copy is a
     *  copy): a copy of @a fid named on from it (nextDuplicateName()) that
     *  is all its own -- its own one-offs, its own copy of a Sequence's
     *  bound scene, plain copies of what the Show Tree made inside it
     *  (ShowTreeController::plainCopy()). Every function made goes into
     *  @a made, the copy first. nullptr if it couldn't be made. */
    Function *duplicateFunction(quint32 fid, QList<quint32> *made = nullptr);

    /**
     * Pattern-agnostic unique-name generator shared by every "increment the
     * last number" caller (function duplication, fixture multi-add, …).
     *
     * Returns @p name unchanged if @p isTaken(name) is false. Otherwise bumps
     * the rightmost run of digits (preserving zero-padding) until an untaken
     * candidate is found — "US #3" → "US #4", "0.9.1-Startup" → "0.9.2-Startup".
     * Falls back to appending " 2", " 3", … when the name has no digits.
     *
     * @p isTaken decides collisions, so the caller controls the namespace
     * (functions in a folder, fixtures in the doc, an accumulating batch, …).
     */
    /** The same for a name that is a MODEL designation ("LM70", "Par 64"). Its
     *  own digits are part of what it is, so they are never bumped -- LM70 must
     *  not become LM71 -- and a taken name gets " #2", " #3"... appended instead.
     *  nextUniqueName() below is for names that already carry a counter. */
    static QString nextUniqueModelName(const QString &name,
                                       const std::function<bool(const QString &)> &isTaken);

    static QString nextUniqueName(const QString &name,
                                  const std::function<bool(const QString &)> &isTaken);

    /** Fixture names are unique: two fixtures called "AT1-3z" (one on the
     *  tower, a stray inventory copy in a corner of the plot) cannot be told
     *  apart anywhere a fixture is picked by name. */
    /** True when a fixture other than @p except is called @p name. */
    bool fixtureNameTaken(const QString &name, quint32 except = UINT_MAX) const;
    /** @p name if no other fixture has it, else the next free "name #2",
     *  "name #3"... -- its own digits are kept ("AT1-3z" is not "AT1-4z"). */
    QString uniqueFixtureName(const QString &name, quint32 except = UINT_MAX) const;
    /** Names more than one fixture has, each with those fixtures' IDs. */
    QMap<QString, QList<quint32> > duplicateFixtureNames() const;
    /** Give every fixture a name of its own: of each set sharing a name the
     *  first patched one (else the lowest ID) keeps it, the rest are
     *  numbered. Only the names in @p only, when given. Returns how many
     *  were renamed. */
    int makeFixtureNamesUnique(const QStringList &only = QStringList());

    /**
     * Step the most-recently-started running Chaser forward/backward.
     * Lets a single pair of surface buttons (SHIFT/BANK on the Mk2)
     * scrub through whatever chaser is in focus without binding each
     * chaser explicitly. No-op if no chaser is running.
     */
    void stepCurrentChaser(int direction);  // -1 = back, +1 = forward

    /**
     * Find an existing Scene whose value-set EXACTLY matches @p values
     * (same fixtures, same channels, same DMX values). @p excludeSceneId
     * is skipped — useful when looking for a duplicate of a scene
     * we're considering swapping.
     * Returns the scene id, or Function::invalidId() if no match.
     */
    quint32 findMatchingScene(
        const QHash<quint32, QHash<quint32, uchar>> &values,
        quint32 excludeSceneId = (quint32)~0) const;

    /** Collections that reference @p sceneId as a child. */
    QList<quint32> collectionsContaining(quint32 sceneId) const;

    /** Swap @p oldSceneId for @p newSceneId in @p collectionId at the
        same insertion index. Returns true on success. */
    bool replaceSceneInCollection(quint32 collectionId,
                                  quint32 oldSceneId,
                                  quint32 newSceneId);

    /** Restore @p sceneId to the snapshot taken when it first became
        edited. No-op if the scene wasn't edited. */
    void revertSceneFromSnapshot(quint32 sceneId);

    /** Currently-running Collection if there's exactly one — else
        Function::invalidId(). Used by Save's "Use existing + add to
        running collection" sugar. */
    quint32 singleRunningCollection() const;

    /** Briefly flash @p fixtureId so the user can spot which physical
        fixture they just toggled in pad-grid sub-selection. Inverts
        the current intensity (off→on if dim, on→off if bright) for
        @p durationMs, then releases. */
    void flashFixture(quint32 fixtureId, int durationMs = 180);

    /**
     * Show-mode lock — when true, programmer parameter writes (slider
     * Parameter mode, GrandMaster, route + non-route) are silently
     * dropped. Selection nav, Save, Revert and pad-mode toggles
     * still work. Toggled by App's Tools → Show Mode Lock action.
     */
    bool isShowLocked() const;
    void setShowLocked(bool locked);

signals:
    void showLockedChanged(bool locked);

public:

    /**
     * Route a programmer write to whichever running Scene "owns" this
     * (fixture, channel) — the most-recently-started running Scene
     * that has a value set on the pair (LTP). Updates the scene's
     * value in place and marks the scene as edited. Returns the scene
     * id on success, or Function::invalidId() if no running scene
     * owns the channel — in that case the caller should fall back to
     * setProgrammerValue() so the write becomes part of a new scene
     * on next Save.
     */
    quint32 routeProgrammerEdit(quint32 fid, quint32 ch, uchar value);

    /** Notify the programmer controller which scene is open in the
     *  Programming canvas.  Clears any palette-specific focus. */
    void setFocusedScene(quint32 sceneId);

    /** Notify the programmer controller which palette (look) is currently
     *  selected in the canvas look list.  Pass QLCPalette::invalidId() to
     *  clear (any matching palette in the focused scene is eligible). */
    void setFocusedPalette(quint32 paletteId);

    /** Try to route a parameter-slider edit at the palette (look) level.
     *  @param qlcChannelGroup  QLCChannel::Group (Pan, Tilt, Intensity, …)
     *  @param groupIndex       0 = primary channel of that group, 1 = secondary
     *  @param rawValue         0–255 slider value
     *  Returns the owning scene id on success, Function::invalidId() to fall
     *  through to the normal per-fixture DMX write. */
    quint32 routeProgrammerEditByChannelType(int qlcChannelGroup, int groupIndex, uchar rawValue);

    /** Re-attempt routing for every raw programmer value against the
        currently-running scenes/chasers/collections. Values captured
        while nothing owned them (e.g. the user edited a look, then
        started the chase that plays it) fold into the now-running
        scene and drop out of the raw value map. Call this just before
        building the Save dialog so "edit a look then start its chase"
        offers Update rather than only Create-new. Returns the number
        of values that got routed. */
    int rerouteProgrammerValues();

    /** Read-only view of scenes with unsaved programmer edits. */
    QSet<quint32> editedSceneIds() const;

    /*********************************************************************
     * Pad-grid mode + per-fixture sub-selection (5×8 matrix on Mk2)
     *********************************************************************/
    /** Current pad-grid mode. Drives what the 40 clip pads do and
        what their LEDs reflect. Modes:
         - PadModeOff:           pads inert + dark
         - PadModeFixtureSelect: pads toggle fixtures within the
                                  active programmer group
         - PadModeGoboSelect:    (next round) pads = gobo capability
                                  ranges
         - PadModeColorPalette:  (next round) pads = preset colors */
    enum PadMode {
        PadModeOff = 0,
        PadModeFixtureSelect,
        PadModeGoboSelect,
        PadModeColorPalette
    };
    Q_ENUM(PadMode)

    PadMode padMode() const;
    void setPadMode(PadMode mode);

    /** The fixture group whose fixtures EXACTLY match the current
        programmer selection — i.e., the unambiguous "active group"
        the pad grid maps fixtures into. Returns invalidId when the
        selection doesn't pin down a single group. */
    quint32 activeProgrammerGroup() const;

    /** Per-fixture refinement within the active group. Empty means
        "all fixtures in the active group are in scope" (default).
        Non-empty means "only these fixtures get programmer writes". */
    QSet<quint32> programmerSubSelection() const;
    bool isInProgrammerSubSelection(quint32 fid) const;
    void toggleInProgrammerSubSelection(quint32 fid);
    void clearProgrammerSubSelection();

    /** True iff the programmer values map has any entries — i.e.,
        Save would create a brand-new Scene from non-routed channels. */
    bool hasProgrammerValues() const;

    /** Read-only view of the non-routed programmer values, keyed by
        fixture id then channel index. The Save dialog uses this to
        show the user what's about to land in the new scene. */
    QHash<quint32, QHash<quint32, uchar>> programmerValues() const;

    /** Discard all in-flight programmer edits: restore each edited
        scene to the snapshot taken before its first edit, drop the
        programmer values map, fire programmerDirtyChanged(false). */
    void revertProgrammer();

signals:
    /** Emitted whenever the programmer selection changes. Listeners
        should re-read programmerSelection() — no payload, since the
        change can be arbitrary (replace/add/remove/toggle/clear). */
    void programmerSelectionChanged();

    /** Emitted whenever the programmer-values map transitions between
        empty and non-empty. Argument: new dirty state. */
    void programmerDirtyChanged(bool dirty);

    /** Emitted when padMode() changes. */
    void padModeChanged(PadMode mode);

    /** Emitted whenever programmerSubSelection() changes. */
    void programmerSubSelectionChanged();

public:
    /** Fork-owned controller holding all programmer-mode state and
        logic. Doc's programmer methods above are thin forwarders to it.
        QObject child of Doc (auto-deleted). */
    ProgrammerController *programmer() const { return m_programmer; }

    /** Drives all active EffectScript instances (tick, DMX, input routing).
        QObject child of Doc (auto-deleted). */
    EffectScriptRunner *effectScriptRunner() const { return m_effectScriptRunner; }

    /** The definitions and scripts the show carries (docs/design/SHOW_EMBEDDING_DESIGN.md):
     *  its own copies in use while it is open; this computer's back when it
     *  is cleared. QObject child of Doc (auto-deleted). */
    ShowEmbedding *showEmbedding() const { return m_showEmbedding; }
    /** Effect looks that would not start, and why (palette id -> reason);
     *  the runner's failures(), for code that does not include it. */
    QHash<quint32, QString> effectFailures() const;

    /** Fork-owned "last-look persistence" holder: keeps a stopped show's final
        look on the rig (Operate) instead of blacking out. QObject child of Doc
        (auto-deleted). */
    LastLookEffect *lastLook() const { return m_lastLook; }

    /** True while last-look persistence is enabled (Operate only). Default on. */
    bool lastLookEnabled() const { return m_lastLookEnabled; }
    void setLastLookEnabled(bool enable);

    /** All fixture IDs a function ultimately drives (recurses containers;
     *  Scene/EFX/RGBMatrix are the fixture-bearing leaves). */
    QList<quint32> functionFixtures(quint32 fid) const;

    /** @p fid plus every function ID nested inside it (recurses containers:
     *  Chaser/Sequence/Collection/Show/Track). Unlike functionFixtures(),
     *  this stops at function IDs rather than resolving through to fixtures —
     *  used by Import to know which functions must travel together as one
     *  unit (e.g. importing a Show must bring its Chasers and their Scenes). */
    QList<quint32> functionFunctions(quint32 fid) const;

    /** First local DMX address (0-511) in @p universe, from @p from on, with
     *  @p channels consecutive free slots -- treating the fixtures in @p ignore
     *  as already moved away -- or 0xFFFFFFFF if the universe has no room.
     *  Used by Import to relocate a fixture whose original address is already
     *  occupied in the target workspace, and by re-addressing. */
    quint32 findFreeAddress(quint32 universe, quint32 channels, quint32 from = 0,
                            const QSet<quint32> &ignore = QSet<quint32>()) const;

    /** Snapshot the current pre-GM output of everything function @p fid drives
     *  and install it as the held last look (so the rig doesn't blackout when
     *  that function releases its faders). Must be called on the timer thread
     *  with the tick's live @p universes. Caller decides whether to invoke. */
    void captureLastLook(quint32 fid, const QList<Universe*> &universes,
                         bool append = false,
                         const QSet<quint32> *only = nullptr) const;

private:
    ProgrammerController *m_programmer = nullptr;
    EffectScriptRunner   *m_effectScriptRunner = nullptr;
    ShowEmbedding        *m_showEmbedding = nullptr;
    LastLookEffect       *m_lastLook = nullptr;
    bool                  m_lastLookEnabled = true;

private slots:
    /** Any new function starting replaces the held last look (whole-look
        replace). Clears the hold. */
    void slotClearLastLookOnStart(quint32 fid);

    /*********************************************************************
     * Fixture Instances
     *********************************************************************/
public:
    /**
     * Add the given fixture to doc's fixture array.
     * If id == Fixture::invalidId(), doc assigns the fixture a new ID and
     * takes ownership, unless there is no more room for more fixtures.
     *
     * If id != Fixture::invalidId(), doc attempts to put the fixture at
     * that exact index, unless another fixture already occupies it.
     *
     * @param fixture The fixture to add
     * @param id The requested ID for the fixture
     * @return true if the fixture was successfully added to doc,
     *         otherwise false.
     */
    /** Give a staged (or already patched) fixture a real universe and address.
     *  Refuses -- returning false and changing nothing -- if the range would
     *  run past the universe or overlap another fixture. Applies the fixture's
     *  channel capabilities to the universe, which addFixture() skipped while
     *  it was in the inventory. */
    bool patchFixture(quint32 id, quint32 universe, quint32 address);

    /** One fixture's new home, for patchFixtures(). */
    struct FixturePatch
    {
        quint32 fixtureId;
        quint32 universe;   //!< zero-based
        quint32 address;    //!< zero-based within the universe
    };

    /** Patch or MOVE several fixtures as one step: all of them, or -- if any
     *  one would run past its universe, overlap a fixture outside the set or
     *  another entry -- none, with @p why saying which. The fixtures being
     *  moved are checked against where the others are GOING, not where they
     *  are now, so a block can shift onto its own old channels. Moving an
     *  already patched fixture is Design mode only, for the reason
     *  unpatchFixture() is. */
    bool patchFixtures(const QList<FixturePatch> &patches, QString *why = NULL);

    /** The same checks as patchFixtures(), changing nothing. @p channels
     *  overrides a fixture's footprint (the mode it is about to be given). */
    bool canPatchFixtures(const QList<FixturePatch> &patches, QString *why = NULL,
                          const QHash<quint32, quint32> &channels = QHash<quint32, quint32>()) const;

    /** Whether any of @p channels channels from @p address in @p universe is
     *  one the venue applied keeps for itself (not ours, docs/design/VENUES.md section
     *  5); @p first gets the first such address. The one check behind
     *  canPatchFixtures(), addFixture() and a patched fixture's move. */
    bool isOnNotOurs(quint32 universe, quint32 address, quint32 channels,
                     quint32 *first = NULL) const;

    /** Whether a patched @p fixture lies wholly below
     *  InputOutputMap::maxUniverses() (its last channel counts, for one
     *  running over a universe's end). An unpatched one always fits.
     *  addFixture(), patchFixtures() and a patched fixture's move refuse
     *  one that doesn't. */
    static bool fitsUniverseLimit(const Fixture *fixture);

    /** Fixtures that loaded unpatched because their address clashed with
     *  another fixture's (see Fixture::addressClash()), in id order. */
    QList<quint32> addressClashes() const;

    /** Take a patched fixture back into the inventory: it keeps its name, its
     *  placement and everything it is in, but releases its channels and stops
     *  writing DMX. Design mode only -- a running function holds channels
     *  resolved against the old address until it is restarted. Returns false
     *  (changing nothing) if the fixture is unknown, already staged, or the
     *  document is in Operate mode. */
    bool unpatchFixture(quint32 id);

    /** Whether a fixture's mode can change to @p newMode (or, with NULL, a
     *  generic dimmer's channel count can change) without breaking what refers
     *  to its channel numbers. Scenes store raw channel indexes, so a fixture a
     *  scene sets directly is locked to its mode; a fixture group's layout
     *  stores head indexes, so a mode with a different head count is refused
     *  too. Palettes and looks built from them are by capability and are fine.
     *  On false, @p why says what stands in the way. */
    bool canChangeFixtureMode(quint32 id, const QLCFixtureMode *newMode, QString *why = NULL) const;

    bool addFixture(Fixture* fixture, quint32 id = Fixture::invalidId(), bool crossUniverse = false);

    /** docs/design/VENUES.md: @p id is a house fixture of the venue applied -- the show
     *  file does not take it (nor its plot place, nor its group heads). A
     *  thin forwarder to ProgrammerController's VenueCorrections. */
    bool isVenueFixture(quint32 id) const;

    /**
     * Delete the given fixture instance from Doc
     *
     * @param id The ID of the fixture instance to delete
     */
    bool deleteFixture(quint32 id);

    /**
     * Replace the whole fixtures list with a new one.
     * This is done by remapping. Note that no signal is emitted to
     * avoid losing scenes and all the stuff connected to fixtures.
     * The caller must be aware on this and reassign all the QLC+ project
     * data previously created.
     *
     * @param newFixturesList list of fixtures that will take place
     */
    bool replaceFixtures(QList<Fixture*> newFixturesList);

    /**
     * Update the channels capabilities of an existing fixture with the given ID
     * @param id The ID of the fixture instance
     * @param forcedHTP A list of channel indices forced to act as HTP
     * @param forcedLTP A list of channel indices forced to act as LTP
     */
    bool updateFixtureChannelCapabilities(quint32 id, QList<int>forcedHTP, QList<int>forcedLTP);

    /**
     * Get the fixture instance that has the given ID
     *
     * @param id The ID of the fixture to get
     */
    Fixture* fixture(quint32 id) const;

    /**
     * Get a list of fixtures ordered by ID
     */
    QList<Fixture*> const& fixtures() const;

    /**
     * Get the number of fixtures currently added to the project
     *
     * @return The number of fixtures
     */
    int fixturesCount() const;

    /**
     * Get the fixture that occupies the given DMX address. If multiple fixtures
     * occupy the same address, the one that has been last modified is returned.
     *
     * @param universeAddress The universe & address of the fixture to look for
     * @return The fixture ID or Fixture::invalidId() if not found
     */
    quint32 fixtureForAddress(quint32 universeAddress) const;

    /**
     * Get the total power consumption of all fixtures in the current
     * workspace.
     *
     * @param[out] fuzzy Number of fixtures without power consumption value
     * @return Total power consumption
     */
    int totalPowerConsumption(int& fuzzy) const;

protected:
    /**
     * Create a new fixture ID
     */
    quint32 createFixtureId();

signals:
    /** Signal that a fixture has been added */
    void fixtureAdded(quint32 fxi_id);

    /** Signal that a fixture has been removed */
    void fixtureRemoved(quint32 fxi_id);

    /** Signal that a fixture's properties have changed */
    void fixtureChanged(quint32 fxi_id);

    /** patchFixtures() patched these fixtures for the FIRST time (out of
     *  the inventory). A re-patch of a placed head is not here: the turn
     *  the person chose for it stands. A clear moment for the views to
     *  look at a head's pan turn (PanTurn). */
    void fixturesPatched(const QList<quint32> &ids);

    /** What every Auto fixture looks like may have changed at once: the
     *  show's "Auto fixtures as their closest stage look" was turned on or
     *  off (MonitorProperties::autoStageLooksChanged(), undo included).
     *  Lists that cache fixture or group icons redo them. */
    void stageLooksChanged();

private slots:
    /** Catch fixture property changes */
    void slotFixtureChanged(quint32 fxi_id);

protected:
    /** Fixtures hash: < ID, Fixture instance > */
    QHash <quint32, Fixture*> m_fixtures;

    /** Fixtures list cache */
    mutable std::atomic<bool> m_fixturesListCacheUpToDate;
    mutable QMutex m_fixturesListMutex;     //!< while the list is worked out again
    QList<Fixture*> m_fixturesListCache;

    /** What the universes were last told a channel is: what says whether it
     *  is still the same one. */
    struct PatchedChannel
    {
        QString name;               //!< the definition's own, shared
        quint32 abs = 0;            //!< absolute: universe << 9 | address
        int group = -1;
        bool fine = false;          //!< the low byte of the one before it
        bool operator==(const PatchedChannel &o) const
            { return abs == o.abs && group == o.group && fine == o.fine && name == o.name; }
        bool operator!=(const PatchedChannel &o) const { return !(*this == o); }
    };
    /** In the order of the absolute channel. A list, not a hash: a show has
     *  one per light, and a QHash takes 2 KB for three channels. */
    typedef QList <PatchedChannel> PatchedChannels;
    /** The one at @p abs, NULL if @p channels has none there. */
    static const PatchedChannel *channelAt(const PatchedChannels &channels, quint32 abs);
    /** What applyFixtureToUniverses() told the universes, by fixture. They
     *  are told again when a light's mode or address has changed since
     *  (slotFixtureChanged()), or the masters hold its old channels. */
    QHash <quint32, PatchedChannels> m_patchedChannels;
    /** @p fixture's channels as it is patched now. */
    static PatchedChannels patchedChannels(const Fixture *fixture);
    /** The 16-bit pairs on @p channels gone, but for another fixture's
     *  (@p id: whose they were). */
    void clearPairs(const PatchedChannels &channels, quint32 id);

    /** Register a patched fixture's channel capabilities/defaults/modifiers
     *  with the universes it lives in, growing them if needed. A channel
     *  another fixture holds is left to it, and one that was in @p before,
     *  the same as now, keeps the value it has. */
    void applyFixtureToUniverses(Fixture *fixture, bool crossUniverse,
                                 const PatchedChannels &before = PatchedChannels());

    /** Map of the addresses occupied by fixtures */
    QHash <quint32, quint32> m_addresses;

    /** Latest assigned fixture ID */
    quint32 m_latestFixtureId;

    /** One past the highest ID a deleted fixture had: a new fixture's ID is
     *  this or more, so a cue that still names the deleted one never lights
     *  the new one. Saved with the show once a fixture has been deleted. */
    quint32 m_fixtureIdMark = 0;
    /** Whether the fixtures the show names have been looked through for
     *  deleted ones (a show saved before the mark was): at the first fixture
     *  added to it. */
    bool m_fixtureNamesRead = false;

    /*********************************************************************
     * Fixture groups
     *********************************************************************/
public:
    /** Add a new fixture group. Doc takes ownership of the group. */
    bool addFixtureGroup(FixtureGroup* grp, quint32 id = FixtureGroup::invalidId());

    /**
     * Remove and delete a fixture group. Doesn't destroy group's fixtures.
     * The group pointer is invalid after this call.
     */
    bool deleteFixtureGroup(quint32 id);

    /** Get a fixture group by id */
    FixtureGroup* fixtureGroup(quint32 id) const;

    /** Get a list of Doc's fixture groups */
    QList <FixtureGroup*> fixtureGroups() const;

    /** The same, by name: for a list or menu people read. */
    QList <FixtureGroup*> fixtureGroupsByName() const;

    /** Whether a new group may have ID @p id: no group has it, no deleted
     *  group had it, and nothing in the show names it (a show saved before
     *  the deleted ones were kept track of). */
    bool isFixtureGroupIdFree(quint32 id) const;

signals:
    void fixtureGroupAdded(quint32 id);
    void fixtureGroupRemoved(quint32 id);
    void fixtureGroupChanged(quint32 id);
    /** What is in a Stage Group (on the plot) may have changed:
     *  MonitorProperties::stageGroupsChanged(), or a light mounted. */
    void stageGroupsChanged();

private slots:
    /** Catch fixture group property changes */
    void slotFixtureGroupChanged(quint32 id);

private:
    /** Create a new fixture group ID */
    quint32 createFixtureGroupId();

private:
    /** Fixture Groups */
    QMap <quint32,FixtureGroup*> m_fixtureGroups;

    /** Latest assigned fixture group ID */
    quint32 m_latestFixtureGroupId;

    /** One past the highest ID a deleted fixture group had: a new group's ID
     *  is this or more, so what still names the deleted one never lights the
     *  new one. Saved with the show once a group has been deleted. */
    quint32 m_fixtureGroupIdMark = 0;

    /*********************************************************************
     * Channel groups
     *********************************************************************/
public:
    /** Add a new channels group. Doc takes ownership of the group. */
    bool addChannelsGroup(ChannelsGroup *grp, quint32 id = ChannelsGroup::invalidId());

    /**
     * Remove and delete a channels group.
     * The group pointer is invalid after this call.
     */
    bool deleteChannelsGroup(quint32 id);

    /** Move a channel group of a given direction amount */
    bool moveChannelGroup(quint32 id, int direction);

    /** Get a channels group by id */
    ChannelsGroup* channelsGroup(quint32 id) const;

    /** Get a list of Doc's channels groups */
    QList <ChannelsGroup*> channelsGroups() const;

private:
    /** Create a new channels group ID */
    quint32 createChannelsGroupId();

signals:
    /** Signal that a channels group has been added */
    void channelsGroupAdded(quint32 chgrp_id);

    /** Signal that a channels group has been removed */
    void channelsGroupRemoved(quint32 chgrp_id);

private:
    /** Channel Groups */
    QMap <quint32,ChannelsGroup*> m_channelsGroups;

    /** Hold the Channel Groups IDs ordered as displayed
     *  in the Fixture Manager panel */
    QList <quint32> m_orderedGroups;

    /** Latest assigned channel group ID */
    quint32 m_latestChannelsGroupId;

    /*********************************************************************
     * Palettes
     *********************************************************************/
public:
    /** Add a new palette. Doc takes ownership of it */
    bool addPalette(QLCPalette *palette, quint32 id = QLCPalette::invalidId());

    /**
     * Remove and delete a palette.
     * The Palette pointer is invalid after this call.
     */
    bool deletePalette(quint32 id);

    /** Get a palette by id */
    QLCPalette *palette(quint32 id) const;

    /** Get a list of Doc's palettes */
    QList <QLCPalette*> palettes() const;

private:
    /** Create a new palette ID */
    quint32 createPaletteId();

signals:
    /** Inform the listeners that a new palette has been added */
    void paletteAdded(quint32 id);

    /** Inform the listeners that a new palette has been removed */
    void paletteRemoved(quint32 id);

private:
    /** Palettes */
    QMap <quint32,QLCPalette*> m_palettes;

    /** Latest assigned palette ID */
    quint32 m_latestPaletteId;

    /*********************************************************************
     * Functions
     *********************************************************************/
public:
    /**
     * Add the given function to doc's function array.
     * If id == Function::invalidId(), doc assigns the function a new ID
     * and takes ownership, unless there is no more room for more functions.
     *
     * If id != Function::invalidId(), doc attempts to put the function at
     * that exact index, unless another function already occupies it.
     *
     * @param function The function to add
     * @param id The requested ID for the function
     * @return true if the function was successfully added to doc, otherwise false.
     */
    bool addFunction(Function* function, quint32 id = Function::invalidId());

    /**
     * Get a list of currently available functions
     *
     * @return List of functions
     */
    QList <Function*> functions() const;

    /**
     * Get a list of currently available functions by type
     *
     * @return List of functions by type
     */
    QList <Function*> functionsByType(Function::Type type) const;

    /**
     * Get a pointer to a Function with the given name
     * @param name lookup Function name
     * @return pointer to Function or null if not found
     */
    Function *functionByName(QString name);

    /**
     * Delete the given function
     *
     * @param id The ID of the function to delete
     * @return true if the function was found and deleted
     */
    bool deleteFunction(quint32 id);

    /**
     * Get a function that has the given ID
     *
     * @param id The ID of the function to get
     * @return A function at the given ID or NULL if not found
     */
    Function* function(quint32 id) const;

    /**
     * Get the next Function ID that will be assigned at the
     * creation of a new Function
     */
    quint32 nextFunctionID();

    /**
     * Set the ID of a function to start every time QLC+ goes
     * in operate mode
     *
     * @param fid The ID of the function
     */
    void setStartupFunction(quint32 fid);

    /**
     * Retrieve the QLC+ startup function
     */
    quint32 startupFunction();

    /**
     * Find the usage of a Function with the specified $fid
     * within Doc
     *
     * @param fid the Function ID to look up for
     * @return a list of Function IDs and, if available, the step position
     */
    QList<quint32> getUsage(quint32 fid);

    /**
     * Announce that a function changed for a reason external to the function
     * itself -- a palette it references being edited, for example, which is
     * not a Function and so has no changed() signal of its own to relay.
     * Marks the doc modified and emits functionChanged(fid), same as a
     * function announcing its own edit would.
     */
    void notifyFunctionChanged(quint32 fid);

protected:
    /**
     * Create a new function Id
     */
    quint32 createFunctionId();

    /**
     * Assign the given function ID to the function, place the function
     * at the same index in m_functionArray, increase function count and
     * emit functionAdded() signal.
     *
     * @param function The function to assign
     * @param id The ID to assign to the function
     */
    void assignFunction(Function* function, quint32 id);

private slots:
    /** Slot that catches function change signals */
    void slotFunctionChanged(quint32 fid);

    /** Slot that catches function name change signals */
    void slotFunctionNameChanged(quint32 fid);

signals:
    /** Signal that a function has been added */
    void functionAdded(quint32 function);

    /** Signal that a function has been removed */
    void functionRemoved(quint32 function);

    /** Signal that a function has been changed */
    void functionChanged(quint32 function);

    /** Signal that a function has been changed */
    void functionNameChanged(quint32 function);

protected:
    /** Functions */
    QMap <quint32,Function*> m_functions;

    /** Latest assigned function ID */
    quint32 m_latestFunctionId;

    /** Startup function ID */
    quint32 m_startupFunctionId;

    /*********************************************************************
     * Monitor Properties
     *********************************************************************/
public:
    /** Returns a reference to the monitor properties instance */
    MonitorProperties *monitorProperties();

    /*********************************************************************
     * Power Distribution
     *********************************************************************/
public:
    /** Returns a reference to the power distribution model instance */
    PowerDistribution *powerDistribution();

    /** The show's speed masters (SpeedMasters). Never null. */
    SpeedMasters *speedMasters() const { return m_speedMasters; }
    /** Cues fired from outside: MSC, OSC (ShowControl). Never null. */
    class ShowControl *showControl() const { return m_showControl; }
    /** The Show Tree: productions and what they bake to
     *  (ShowTreeController). Never null. */
    class ShowTreeController *showTree() const { return m_showTree; }
    /** The Show Tree's current production (P5): what GO, the footer, VC
     *  and show control play. Forwarders only; ShowTreeController keeps it.
     *  Invalid: none (GO plays the main cue list as it is set). */
    quint32 currentProduction() const;
    bool setCurrentProduction(quint32 productionId);
    /** The everyday palette operations and their one undo stack, shared
     *  by the Show Tree and the Programming tab (PaletteOps). Never null. */
    class PaletteOps *paletteOps() const { return m_paletteOps; }
    /** What changed since the last save (the footer's "Unsaved changes"). */
    class ChangeJournal *changeJournal() const { return m_changeJournal; }
    /** Holds fixtures to their maximum draw (PowerLimiter) */
    class PowerLimiter *powerLimiter() const { return m_powerLimiter; }
    /** The fixture groups' intensity masters (GroupMasters). Never null. */
    class GroupMasters *groupMasters() const { return m_groupMasters; }

    /** Opens a lit head's shutter when nothing sets it (the show's setting) */
    class ShutterAutoOpen *shutterAutoOpen() const { return m_shutterAutoOpen; }

    /** Whether opening the show starts web access, and on which port (the
     *  show's setting; the server is the webaccess library's) */
    class ShowWebAccess *webAccess() const { return m_webAccess; }

    /** MIDI and OSC controls bound straight to functions, cue lists, cues
     *  and hits (the Control Map; saved with the show). Never null. */
    class ControlMap *controlMap() const { return m_controlMap; }
    /** This computer's desk: its STOP, Grand Master, GO and Back, kept in
     *  this computer's settings and never in the show (DeskRecord). A new
     *  show keeps it. Never null. */
    class DeskRecord *deskRecord() const { return m_deskRecord; }
    /** What each known control surface needs set on the device itself:
     *  its init on connect, replug and wake, the lamp check and Align
     *  (SurfaceSetup). */
    class SurfaceSetup *surfaceSetup() const { return m_surfaceSetup; }

    /** Whether opening the show goes to Operate, and the PIN that leaving
     *  Operate asks for (the show's settings; App acts on them) */
    class ShowOperate *operateSettings() const { return m_operate; }
    /** Which buttons of the game controller and the boards fire which hits */
    class HitButtons *hitButtons() const { return m_hitButtons; }
    /** The show's crew stations and their phones' live state
     *  (docs/design/CREW_CALLS.md); saved with the show */
    class CrewCalls *crewCalls() const { return m_crewCalls; }
    /** Named values other apps send while the show runs (LIVE_INPUTS.md) */
    class LiveInputs *liveInputs() const { return m_liveInputs; }
    /** "Are you ready?": every crew station and hazard spotter asked at once
     *  (live, never saved) */
    class ReadyCheck *readyCheck() const { return m_readyCheck; }
    /** Where the curtains, lifts and turntables are, and what GO or Back
     *  would move, in words */
    class StageMachines *stageMachines() const { return m_stageMachines; }
    /** Teaching mode (a flag saved with the show; docs/features/teaching.md) */
    class TeachingSettings *teachingSettings() const { return m_teaching; }
    /** Show Review: the show's acceptances and its last review
     *  (docs/features/show-review.md); saved with the show */
    class ShowReview *showReview() const { return m_showReview; }
    /** The Teaching show's "what just happened" log (does nothing unless Teaching is on) */
    class GoLog *goLog() const { return m_goLog; }

    /** Applies the fixtures' output rules (Blackout / Grand Master exempt,
     *  Switch, OnAtOpen) to the universes (OutputRuleKeeper) */
    class OutputRuleKeeper *outputRuleKeeper() const { return m_outputRuleKeeper; }
    /** Test mode on Connections' DMX map: single channels held over the
     *  show (testchannels.h). Never null; never saved. */
    class TestChannels *testChannels() const { return m_testChannels; }

    /*********************************************************************
     * Network Topology
     *********************************************************************/
public:
    /** Returns a reference to the network/cabling topology model instance */
    NetworkTopology *networkTopology();

    /*********************************************************************
     * Timecode
     *********************************************************************/
public:
    /** Returns the shared timecode source (e.g. MIDI Time Code) that the
     *  Show timeline can follow. Lazily created. */
    TimecodeSource *timecodeSource();
    /** Cues at a timecode: alive once timecodeSource() has been made. */
    class TimecodeCues *timecodeCues() { timecodeSource(); return m_timecodeCues; }
    /** Cue lists on the Show timeline, and cues that play, stop or jump
     *  it (TimelineCues). */
    class TimelineCues *timelineCues() const { return m_timelineCues; }

    /*********************************************************************
     * Load & Save
     *********************************************************************/
public:
    /**
     * Load contents from the given XML document
     *
     * @param root The Engine XML root node to load from
     * @param loadIO Parse the InputOutputMap tag too
     * @return true if successful; false without an Engine node, or when the
     *         XML is cut short or not well formed (what came before the
     *         fault is loaded, and errorLog() says so)
     */
    bool loadXML(QXmlStreamReader &doc, bool loadIO = true);

    /**
     * Save contents to the given XML file.
     *
     * @param doc The XML document to save to
     * @param forStockQlc A .qxw, for QLC+ 4 too: the Inventory's (staged)
     *        fixtures go in a <StagedFixtures> element of their own, which
     *        QLC+ 4 reads past. As plain <Fixture>s it took each one as
     *        patched at universe 1 address 1, kept the first and deleted
     *        the rest -- and any patched fixture they overlapped there.
     * @return true if successful, otherwise false
     */
    bool saveXML(QXmlStreamWriter *doc, bool forStockQlc = false);

    /**
     * What to say about a show file whose XML is cut short or not well
     * formed (@a doc has an error): its line, and that what came before it
     * is what was opened.
     */
    static QString damagedFileMessage(const QXmlStreamReader &doc);

    /**
     * Append a message to the Doc error log. This can be used to display
     * errors once a project is loaded.
     */
    void appendToErrorLog(QString error);

    /**
     * Clear any previously filled error log
     */
    void clearErrorLog();

    /**
     * Retrieve the error log string, filled during a project load
     */
    QString errorLog();

private:
    /**
     * Calls postLoad() for each Function after everything has been loaded
     * to do post-load cleanup & mappings.
     */
    void postLoad();

    QString m_errorLog;
};

/* Out here, not inside Doc: a class body in front of its signals hides them
   from DllSignals_Test's reading of this header. */
class Doc::NothingToSave
{
public:
    explicit NothingToSave(Doc *doc) : m_doc(doc) { ++m_doc->m_nothingToSave; }
    ~NothingToSave() { --m_doc->m_nothingToSave; }
private:
    Q_DISABLE_COPY(NothingToSave)
    Doc *m_doc;
};

/** @} */

#endif
