/*
  Q Light Controller Plus
  programmercontroller.h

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

#ifndef PROGRAMMERCONTROLLER_H
#define PROGRAMMERCONTROLLER_H

#include <QObject>
#include "qlcengine_export.h"
#include <QList>
#include <QSet>
#include <QHash>
#include <QMap>
#include <QColor>
#include <QRecursiveMutex>
#include <QSharedPointer>
#include <QTimer>
#include <QElapsedTimer>
#include <QVector3D>
#include <QPointF>

#include "controllerscheme.h"
#include "padnames.h"
#include "touchpadgesture.h"
#include "padtriggers.h"
#include "followspotframing.h"
#include "followspotoperator.h"
#include "scenevalue.h"
#include "doc.h"
#include "inputoutputmap.h"
#include "stagetarget.h"

class ProgrammerFlasher;
class HighlightEffect;
class FocusSession;
class FocusCalls;
class FixtureGroupUsage;
class LightsAsGroup;
class FocusCallCue;
class RefineSession;
class BoardCueEdit;
class PadRun;
class ControllerJobs;
class VenueCorrections;
class ControllerKeepAlive;
class ParkEffect;
class MarkEffect;
class MarkPlanner;
class FollowSpotMover;
class QLCPalette;
class Scene;
class GenericFader;
class QXmlStreamReader;
class QXmlStreamWriter;

/**
 * Fork-owned holder for all "programmer mode" state and logic.
 *
 * Doc keeps thin forwarder methods (its public API is unchanged) that
 * delegate to this controller, so no call sites or connect() sites
 * elsewhere need to change. This keeps the programmer feature off the
 * shared engine file's merge-conflict surface.
 *
 * The controller is a QObject child of Doc (auto-deleted) and reaches
 * Doc only through Doc's public methods via the m_doc back-pointer.
 */
class QLC_ENGINE_EXPORT ProgrammerController final : public QObject
{
    Q_OBJECT

public:
    ProgrammerController(Doc *doc);
    ~ProgrammerController() override;

    /** Everything a Revert has to put back. Scene::clear() wipes the baked
     *  values, the fixture list, the group list AND the attached palette
     *  ids, so a values-only snapshot would silently gut the scene. */
    struct SceneSnapshot
    {
        QList<SceneValue> values;
        QList<quint32> fixtures;
        QList<quint32> fixtureGroups;
        QList<quint32> palettes;
        /** Attached palettes' values at snapshot time: a palette-routed edit
         *  mutates the shared QLCPalette itself, which no scene-level state
         *  would restore. */
        QHash<quint32, QVariantList> paletteValues;
    };

    /*********************************************************************
     * Programmer selection
     *********************************************************************/
public:
    /** Where the lights selected were picked. The Show Tree's command line
     *  names the ones picked away from the tree after the cue it is on
     *  ("1.2.1 · USTs>"); a layer picked in the tree is its path. */
    enum PickPlace
    {
        PickedElsewhere,    //!< A board, a menu, another tab
        PickedInTree,       //!< A layer row of the Show Tree
        PickedOnPlot,       //!< The Lighting Studio's plot: a click or a lasso
        PickedInRigView     //!< The Rig Overview or a structure's editor
    };
    QList<quint32> programmerSelection() const;
    /** Select @a fixtureIds, picked at @a place. The same lights again keep
     *  the place they had unless a place is given. */
    void setProgrammerSelection(const QList<quint32>& fixtureIds, PickPlace place = PickedElsewhere);
    /** Where programmerSelection() was picked (PickedElsewhere: nothing is
     *  selected, or it was changed since). programmerSelectionChanged() says
     *  when it changes, with the lights or without. */
    PickPlace pickPlace() const;
    /** What the plot and the Rig Overview mark, and what a click there adds
     *  to: the lights picked in one of them. What the Show Tree, a list or a
     *  board selects isn't outlined while designing (the owner, 2026-12-30:
     *  "just when selecting in the rig"). In Operate, the lights being
     *  steered wherever they were picked, but for a layer in the tree. */
    QList<quint32> markedSelection() const;
    /** What was said and asked about lights that are all of a group's. */
    LightsAsGroup *lightsAsGroup() const { return m_lightsAsGroup; }
    void addToProgrammerSelection(const QList<quint32>& fixtureIds);
    void removeFromProgrammerSelection(const QList<quint32>& fixtureIds);
    void toggleInProgrammerSelection(const QList<quint32>& fixtureIds);
    void clearProgrammerSelection();
    bool isInProgrammerSelection(quint32 fixtureId) const;
    bool allInProgrammerSelection(const QList<quint32>& fixtureIds) const;

    QColor programmerColor() const;
    void setProgrammerColorComponent(int qlcPrimaryColour, uchar value);

    /*********************************************************************
     * Programmer Values
     *********************************************************************/
public:
    void setProgrammerValue(quint32 fixtureId, quint32 channel, uchar value);
    void clearProgrammerValues();
    bool isProgrammerDirty() const;
    quint32 saveProgrammerAsScene(const QString &name);

    QList<Doc::SaveBucket> proposedSaveBuckets() const;
    QList<Doc::SaveBucket> splitBucketByGroup(const Doc::SaveBucket &bucket) const;
    quint32 saveBucketAsScene(const Doc::SaveBucket &bucket,
                              const QString &name,
                              const QString &path);
    quint32 saveBucketAsGroupScene(const Doc::SaveBucket &bucket,
                                   const QString &name,
                                   const QString &path);

    void stepCurrentChaser(int direction);

    quint32 findMatchingScene(
        const QHash<quint32, QHash<quint32, uchar>> &values,
        quint32 excludeSceneId = (quint32)~0) const;

    /** One place a palette or function is used, for "where is this used"
     *  questions before a delete (and the look editor's "used by" line). */
    struct Usage
    {
        enum Kind { SceneLook, EffectBinding, CollectionMember, ChaserStep, ShowItem };
        Kind kind;
        quint32 ownerId;   ///< the scene / effect palette / container using it
        QString ownerName;
        int position;      ///< 1-based look row / chaser step; slot-less = 0
        QString slot;      ///< EffectBinding: the effect's palette slot
    };

    /** Scenes that have palette $pid as a look (with the look's row) and
     *  effect looks that bind it to one of their slots. */
    QList<Usage> paletteUsage(quint32 pid) const;

    /** Collections, chasers (each step) and shows that use function $fid. */
    QList<Usage> functionUsage(quint32 fid) const;

    /** One readable line per use ("Scene “Base” — look 2"). */
    static QStringList usageLines(const QList<Usage> &uses);

    QList<quint32> collectionsContaining(quint32 sceneId) const;
    bool replaceSceneInCollection(quint32 collectionId,
                                  quint32 oldSceneId,
                                  quint32 newSceneId);
    void revertSceneFromSnapshot(quint32 sceneId);
    quint32 singleRunningCollection() const;
    void flashFixture(quint32 fixtureId, int durationMs = 180);

    /*********************************************************************
     * Highlight mode
     *********************************************************************/
public:
    /** Toggle highlight on/off. When on, selected fixtures are driven to
     *  full white on every DMX tick (bypasses running functions). */
    bool isHighlightActive() const;
    /** @p fadeMs: off over that long (Fade and stop). */
    void setHighlightActive(bool active, uint fadeMs = 0);

    /*********************************************************************
     * Focus mode (docs/design/FOCUS_MODE_DESIGN.md)
     *********************************************************************/
public:
    /** The rig-alignment session. While it is active it owns the
     *  controller: the bound stick (the follow spot's path) nudges the
     *  current head's calibration offsets instead of moving an aim target,
     *  the right stick nudges finely, and the buttons step, save, revert...
     *  by gamepad role. Never null. */
    FocusSession *focusSession() const { return m_focusSession; }

    /** The show's focus calls (saved with it). Never null. */
    FocusCalls *focusCalls() const { return m_focusCalls; }
    /** Where each fixture group is used in the show (the Fixtures tab's
     *  Used column), built on first use. Never null. */
    FixtureGroupUsage *groupUsage();
    /** The venue corrections beside the show file (board Q105). Never null. */
    VenueCorrections *venueCorrections() const { return m_venues; }
    /** A focus-call cue in a playing list: armed, Start begins the calls.
     *  Never null. */
    FocusCallCue *focusCallCue() const { return m_focusCallCue; }

    /** The emergency stop struck, from any route (OutputRuleKeeper::
     *  emergencyStopStruck(), rule E9; on the main thread): the pad's one
     *  stopped state first (PadRun::stopStruck(): disarmed, red), then
     *  "Everything is off", so a focus tool lighting the rig through its
     *  own layer ends -- Quick focus, Venue focus (its cue let go of,
     *  quietly: the stop says what happened) and Focus this cue / the pad's
     *  walk. What they had not saved is put back; a focus's unsaved
     *  lights are kept as a draft first, from memory, after its light is
     *  out (FocusSession::stopForEmergency(), Q258). */
    void endToolsForStop();

    /** How Focus mode, Focus calls and Refine tell the operator where they
     *  are: the rig's blinks, the voice, or both (the operator's choice, kept
     *  by the UI in Settings, not in the show). Lights only: nothing is said
     *  but what Say the light is asked for. */
    ControllerScheme::Feedback operatorFeedback() const { return m_feedback; }
    void setOperatorFeedback(ControllerScheme::Feedback feedback);
    /** The next one, said ("Feedback: lights only."): RS held, or Shift+W. */
    void cycleOperatorFeedback();
    /** Voice detail: Terse, Standard or Verbose, for all three tools
     *  (ControllerScheme's phrase table); this computer's, beside Feedback. */
    ControllerScheme::VoiceDetail voiceDetail() const { return m_voiceDetail; }
    void setVoiceDetail(ControllerScheme::VoiceDetail detail);

    /** The pad itself (board Q126): its light bar in the status lamp's colour
     *  (an invalid colour: back to its own), and buzzes. Sent to the
     *  controller's plugin as feedback (QLCIOPlugin::sendFeedBack(), params
     *  {"gamepad": "light", "rgb": "#rrggbb"} or {"gamepad": "rumble",
     *  "pulses": n}); a plugin or pad that cannot do it ignores it. */
    void setPadLight(const QColor &colour);
    /** @p universe: the pad that buzzes -- kAllPads: every pad (the stop);
     *  UINT_MAX: the pad whose action it is (feedbackPad()). */
    void padRumble(int pulses, int lengthMs = ControllerScheme::rumbleShortMs(),
                   quint32 universe = UINT_MAX);
    /** Every pad, for padRumble() (one line of a pad listed twice). */
    static constexpr quint32 kAllPads = UINT_MAX - 1;
    /** Feedback goes to the pad whose action it is (review of 0.4.11's
     *  jobs, CONTROLLER_JOBS.md 9): the pad an input event came from
     *  while it is handled; else the pad the state is on (statePad());
     *  else the tools' pad (UINT_MAX, focusController()). */
    quint32 feedbackPad() const;
    /** With more than one pad, the pad the state is on: the runner armed,
     *  the venue focus's pad in FOCUS, a tool's owner (UINT_MAX: none, or
     *  one pad -- the tools' pad, as ever). The light and the triggers. */
    quint32 statePad() const;
    /** Something important for the operator on stage (board Q131): said
     *  in every feedback setting, the selection's slow long blink, one
     *  long buzz. Warnings, refusals, the controller lost or back, the
     *  venue asked. */
    void warnOperator(const QString &text);
    /** Speak @p text at @p priority (ControllerScheme::Priority): where
     *  and confirmations follow the Feedback setting; important lines go
     *  through warnOperator(). */
    void tellOperator(const QString &text, int priority);
    /** Board Q140, the freeze chord (both stick clicks, or H): every light
     *  holds where it is -- nothing on the controller moves anything, the
     *  breathing and blinks stop -- "Holding."; again: "Released." */
    bool isHolding() const { return m_holding; }
    void setHolding(bool on);
    void toggleHolding() { setHolding(!m_holding); }
    QColor padLight() const { return m_padLight; }
    /** The feel of the pad's adaptive triggers (a DualSense; nothing
     *  elsewhere), last asked for. @p force: ask again even when it is
     *  the same (the pad came back). */
    void setPadTriggers(const PadTriggers::State &state, bool force = false);
    PadTriggers::State padTriggers() const { return m_padTriggers; }
    int padRumbles() const { return m_padRumbles; }
    /** Refine: the controller on a Show Tree cue's own values. Never null. */
    RefineSession *refineSession() const { return m_refineSession; }
    /** A board's encoders on the Show Tree's open layer, kept by its
     *  Record into Cue / Update Cue (docs/features/control-surfaces.md).
     *  Its own pending work, apart from the pad's Refine. Never null. */
    BoardCueEdit *boardCueEdit() const { return m_boardCueEdit; }
    /** The pad's Run role (0.4): GO, Back, Sub GO, Stop and the list from
     *  the controller, through ShowControl::run() with RoutePad, while no
     *  tool has the pad. Never null. */
    PadRun *padRun() const { return m_padRun; }
    /** What each game controller is for, on this computer (Run cues,
     *  Follow spot, Focus; docs/design/CONTROLLER_JOBS.md). Never null. */
    ControllerJobs *controllerJobs() const { return m_controllerJobs; }
    /** @p universe's input is a game controller's (a HID profile, a pad
     *  kind, or any control with a gamepad role). */
    bool isPadUniverse(quint32 universe) const;
    /** The gamepad role (GamepadRole::Role) of @p channel of @p universe
     *  when that input is a game controller's (isPadUniverse()); None
     *  otherwise. What the pad's owner in ControlOwners names (Q324). */
    int padRole(quint32 universe, quint32 channel) const;
    /** What the pad on @p universe calls its controls: the plugin's kind,
     *  else focusController()'s guess for it (Xbox with none). */
    PadNames::Family padFamilyOf(quint32 universe) const;
    /** Pads are connected and none has the Follow spot job: said where the
     *  follow spot is set up ("No controller has the Follow spot job.");
     *  empty otherwise. */
    QString followSpotJobNote() const;

    bool saveFocusCallsXML(QXmlStreamWriter *doc) const;
    bool loadFocusCallsXML(QXmlStreamReader &root);

    /** Keeps the controller read while Focus mode or the follow spot uses
     *  it (no App Nap), and says when it is paused and why. Never null. */
    ControllerKeepAlive *controllerKeepAlive() const { return m_keepAlive; }

    /** The controller Focus mode would use: the patched input whose profile
     *  names the controls Focus mode works with (by role, or the usual
     *  names), preferring the one the follow-spot stick is bound to. */
    struct FocusController
    {
        bool present = false;
        quint32 universe = 0;
        QString name;               ///< the device, as the input patch names it
        QString profile;            ///< its controller profile, if it says
        /** Why its input is not arriving, when the plugin knows
         *  (QLCIOPlugin::inputProblem()); empty otherwise. */
        QString problem;
        /** Each control found, GamepadRole::Role -> the profile's name for
         *  it (empty when the profile names it only by role). */
        QMap<int, QString> controls;
        /** What its controls are called (board Q170): from the plugin
         *  (QLCIOPlugin::inputDeviceKind()), else PadNames::guess(). */
        PadNames::Family family = PadNames::Xbox;
    };
    /** The pad the focus tools read (its owner first, then a pad with the
     *  Focus job, then the most controls); @p only: describe that
     *  universe's pad alone. */
    FocusController focusController(quint32 only = UINT_MAX) const;
    /** A game controller connected to this computer that no universe
     *  takes input from (build 4910: a DualShock 4 plugged in showed no
     *  Pad chip, since only a patched pad counted). */
    struct UnpatchedPad
    {
        QString plugin;
        quint32 line = UINT_MAX;
        QString name;               ///< the plugin's name for the line
        QString kind;               ///< QLCIOPlugin::inputDeviceKind()
    };
    QList<UnpatchedPad> unpatchedPads() const;
    /** Patch @p pad's input to the first universe with no input (one is
     *  added when every universe has one), undoable. The universe used in
     *  @p universe. False: the pad is gone or already patched. */
    bool patchPad(const UnpatchedPad &pad, quint32 *universe = nullptr);
    /** "DUALSHOCK 4 Wireless Controller (DE:4C:...)" as a person calls it:
     *  "DUALSHOCK 4"; a wired PlayStation pad that names only its maker by
     *  its @p kind. */
    static QString shortPadName(const QString &name, const QString &kind);
    /** The family of the pad whose action it is (feedbackPad(); else the
     *  pad the tools use; Xbox with none): what every line that names a
     *  control calls it (PadNames). */
    PadNames::Family padFamily() const;
    /** @p text with its control tokens ("{A} keeps it") in the words of
     *  that pad. */
    QString padText(const QString &text) const;
    /** A button of gamepad role @p role (GamepadRole::Role) is held down on
     *  any pad, as the chords read it (a walk's follow waits for a View
     *  chord to be let go). */
    bool isControllerRoleHeld(int role) const;
    /** The pad on @p universe uses the controller tools now (the Run role
     *  starting a venue focus from it): it is their owner, if none is. */
    void claimController(quint32 universe);
    /** A venue focus start given up or refused (the focus cue waits,
     *  Armed, again): its owner is let go once the event that did it is
     *  done, so any pad with Focus may start it (review 0.4.10, H1). */
    void releaseControllerSoon();
    /** A walk the pad's press claimed the tools for, refused at once (in
     *  Operate, after the stop, no cue): let go now, if nothing uses them
     *  -- another pad's press already queued behind it (its arm chord, with
     *  a focus cue waiting) is never refused as "in use". */
    void releaseControllerNow() { releaseOwnerIfIdle(); }

    /** Board Q170, a PlayStation pad's touchpad as a trackpad: a finger
     *  dragged right across the whole pad nudges pan this many degrees
     *  (times the profile's sensitivity), like the sticks' Nudge; two
     *  fingers up the whole pad narrow the beam touchBeamDegrees(), across
     *  it focus touchFocusSpan() of the way. */
    static constexpr float touchDegrees() { return 4.0f; }
    static constexpr float touchBeamDegrees() { return 20.0f; }
    static constexpr float touchFocusSpan() { return 0.5f; }
    /** Board Q135, two pads: the universe of the pad that owns the
     *  controller tools now -- the first to press Start (or, for a tool
     *  started on the laptop, any button); invalid while none does. Every
     *  other pad is ignored, and told so ("Another controller is in use."). */
    quint32 controllerOwner() const { return m_ownerUniverse; }
    /** The owning pad's name, empty with no owner. */
    QString controllerOwnerName() const;

    /** Why light @p fid (invalid: any) would not show what a controller
     *  tool sends -- Blackout on, the Grand Master at zero, its universe
     *  with no output -- in words; empty when nothing is in the way. */
    QString rigOutputProblem(quint32 fid) const;

    /** The controller went away while a tool used it, and is not back. */
    bool isControllerLost() const { return m_padLost; }

    /*********************************************************************
     * Park (hold fixtures out of cue output)
     *********************************************************************/
public:
    /** Park @p fixtureIds: capture each fixture's current output values and
     *  hold them on every DMX tick (forceLTP), overriding running functions,
     *  until unparked. Persists to the workspace. */
    void parkFixtures(const QList<quint32> &fixtureIds);
    /** Release the park on @p fixtureIds. */
    void unparkFixtures(const QList<quint32> &fixtureIds);
    /** What @p fixtureId is parked at (channel -> value), and park it at
     *  that: a deleted light put back is parked as it was. */
    QHash<quint32, uchar> parkedValues(quint32 fixtureId) const;
    void parkFixtureAt(quint32 fixtureId, const QHash<quint32, uchar> &values);
    /** Release every park. */
    void unparkAllFixtures();
    bool isFixtureParked(quint32 fixtureId) const;
    QList<quint32> parkedFixtures() const;
    bool hasParkedFixtures() const;

    /** Workspace persistence — driven by Doc's thin forwarders. */
    bool saveParkXML(QXmlStreamWriter *doc) const;
    bool loadParkXML(QXmlStreamReader &root);

    /*********************************************************************
     * Mark / move-in-black (pre-position dark fixtures for the next cue)
     *********************************************************************/
public:
    /** Mark @p fixtureIds: capture each fixture's current NON-intensity output
     *  (pan/tilt, colour, gobo, beam…) and hold it on every DMX tick, so a dark
     *  mover pre-sets to where it'll be revealed. Auto-releases when a real cue
     *  lights the fixture; manual unmark also available. Persists. */
    void markFixtures(const QList<quint32> &fixtureIds);
    /** Release the mark on @p fixtureIds. */
    void unmarkFixtures(const QList<quint32> &fixtureIds);
    /** Release every mark. */
    void unmarkAllFixtures();
    bool isFixtureMarked(quint32 fixtureId) const;
    QList<quint32> markedFixtures() const;
    bool hasMarkedFixtures() const;

    bool saveMarkXML(QXmlStreamWriter *doc) const;
    bool loadMarkXML(QXmlStreamReader &root);

    /** Automatic move-in-black: peek the next cue and pre-position dark movers
     *  that it will reveal. ONE setting of the show, saved with it; the
     *  Programming tab, the Show Tree and Settings are all views of it and
     *  follow autoMoveInBlackChanged(). */
    void setAutoMoveInBlack(bool enable);
    bool isAutoMoveInBlack() const;
    /** Minimum lead time (ms) before the next cue to still pre-set (dark-gap).
     *  A change emits autoMoveInBlackChanged() too, so every view follows. */
    void setMoveInBlackDarkGapMs(int ms);
    int  moveInBlackDarkGapMs() const;
    /** Back to a new show's: off, the default lead time (Doc::clearContents,
     *  so a show without <MoveInBlack> doesn't inherit the last one's). */
    void resetMoveInBlack();
    /** Fixtures auto move-in-black is pre-positioning right now. */
    int moveInBlackPresetCount() const;
    /** A stop: the automatic move in black's pre-sets go (MarkPlanner::letGo()) */
    void letGoOfMoveInBlack();

    bool saveMoveInBlackXML(QXmlStreamWriter *doc) const;
    bool loadMoveInBlackXML(QXmlStreamReader &root);

    /*********************************************************************
     * Follow spot: where the operator stands
     *********************************************************************/
public:
    /** Where the follow-spot operator stands and faces, for the stick
     *  (followSpotOperatorStick()) in the venue applied now: the one set for
     *  both, else for the venue with any stick, else front of house. */
    FollowSpotOperator followSpotOperator() const;
    /** Whose operator that is: the stick bound now (followSpotStickName()),
     *  else the last one there was -- a pad asleep or unplugged keeps its
     *  operator; it is not front of house until it wakes. Empty: any stick. */
    QString followSpotOperatorStick() const;
    /** Set it for the stick bound now in the venue applied now (no venue:
     *  the show's own; no stick: any stick). The stick is turned at once. */
    void setFollowSpotOperator(const FollowSpotOperator &op);
    /** The same, for a stick and venue named (tests, a venue renamed). */
    FollowSpotOperator followSpotOperatorFor(const QString &venue, const QString &stick) const;
    void setFollowSpotOperatorFor(const QString &venue, const QString &stick, const FollowSpotOperator &op);
    /** Every one set, by venue then stick. */
    QMap<QPair<QString, QString>, FollowSpotOperator> followSpotOperators() const { return m_operators; }
    /** Where the operator stands now, world metres (its preset's place on this stage). */
    QPointF followSpotOperatorPosition() const;
    /** Hold LS while a follow spot plays and push a stick toward centre
     *  stage: on LS's release the facing is set from it (15-degree steps).
     *  True while LS is held for it. */
    bool isRecalibratingFacing() const { return m_recalHeld; }
    /** A new show's: none set (Doc::clearContents). */
    void resetFollowSpotOperators();

    bool saveFollowSpotOperatorsXML(QXmlStreamWriter *doc) const;
    bool loadFollowSpotOperatorsXML(QXmlStreamReader &root);

signals:
    /** Emitted when the mark set changes (add/remove/auto-release) so the 2D
     *  monitor can refresh its ghost outlines. */
    void markChanged();
    /** Auto move-in-black toggled, or its lead time changed (so every view
     *  of the setting tracks it). */
    void autoMoveInBlackChanged(bool enable);
    /** Auto move-in-black's own pre-sets changed: @p count fixtures are
     *  being pre-positioned in black now. */
    void moveInBlackPresetsChanged(int count);
    /** Marked (positioned-but-dark) fixtures that no upcoming cue is about to
     *  light -- a pre-set nothing is going to reveal. Forwarded verbatim from
     *  MarkPlanner so the UI doesn't need to reach into it directly. Checked
     *  regardless of isAutoMoveInBlack() (manual marks dangle too). */
    void dangleFixturesChanged(const QList<quint32> &fixtureIds);

    /*********************************************************************
     * Design-mode joystick (writes pan/tilt into the focused scene)
     *********************************************************************/
public:
    /** Apply current pan/tilt norm values as scene values on the focused scene.
     *  Called in Design mode; no-op if no scene is focused or no fixtures selected. */
    void applyDesignJoystick();

    /** Nudge a PanTilt-type palette's stored value by a relative degree delta
     *  (e.g. from a relative MIDI encoder) — the raw palette-value authoring
     *  applyDesignJoystick() explicitly does NOT do for a "Standard Pan/Tilt"
     *  look (fixed-angle, no floor geometry to drag). Deliberately takes the
     *  palette id directly rather than reading m_focusedPaletteId/
     *  m_focusedSceneId — that tracking only updates when a scene is freshly
     *  opened in the Programming tab and doesn't survive an app relaunch, so
     *  it can go stale relative to what's actually on screen; callers should
     *  pass whatever palette id the UI is really showing (e.g.
     *  ProgrammingManager::currentPaletteId()). No-op if the palette isn't a
     *  PanTilt type (an Aim look uses the joystick's existing floor-target
     *  path instead, applyDesignJoystick() above) — refreshes every scene
     *  that actually references the palette, not just one assumed "focused"
     *  scene, since a palette can be shared. */
    void nudgeDesignPanTilt(quint32 paletteId, float dPanDeg, float dTiltDeg);

    /** Set one channel of a Color-type palette's stored value directly —
     *  faders are absolute (unlike the relative encoders nudgeDesignPanTilt()
     *  serves), so this writes @p value straight in rather than nudging.
     *  @p channelIndex: 0=R, 1=G, 2=B, 3=White, 4=Amber, 5=UV. Same
     *  explicit-paletteId contract as nudgeDesignPanTilt() (pass
     *  ProgrammingManager::currentPaletteId()); no-op if the palette isn't a
     *  Color type. Refreshes every scene that references the palette. */
    void setDesignColorChannel(quint32 paletteId, int channelIndex, uchar value);

    /** Set a Dimmer-type palette's stored intensity directly. Same
     *  explicit-paletteId contract as nudgeDesignPanTilt(); no-op if the
     *  palette isn't a Dimmer type. */
    void setDesignDimmerValue(quint32 paletteId, uchar value);

    /** Write @p value to fixture @p fixtureId's DMX channel @p channel live —
     *  the general-purpose, palette-agnostic raw write the above three
     *  methods deliberately don't need (they go through a palette a running
     *  Scene already re-evaluates every tick). This is for P2 "selection
     *  mode": writes for an arbitrary set of selected fixtures that may not
     *  share one palette. Mirrors VCSlider::writeDMXLevel's mechanism
     *  exactly (ui/src/virtualconsole/vcslider.cpp) — grabs (or reuses) a
     *  fader on the fixture's universe via Universe::requestFader(), sets
     *  the target on that channel's FadeChannel. This is safe as a one-shot
     *  call, not a per-tick one: Universe::processFaders() (called every
     *  tick by the engine's own DMX loop, independent of the caller) writes
     *  every outstanding requested fader on its own, so the target persists
     *  without this method being re-invoked every frame. Also routes the
     *  edit for Save-bookkeeping the same way (Doc::routeProgrammerEdit(),
     *  falling back to Doc::setProgrammerValue()). No-op if the fixture or
     *  its universe can't be resolved. */
    void writeChannelLive(quint32 fixtureId, quint32 channel, uchar value);

    /** Finalize a design-mode joystick edit: the Aim target was moved live on
     *  every tick, so this just marks the scene edited and clears stage-aim
     *  state.  Called when the user confirms Save in the Programming tab. */
    void commitDesignJoystick();

    /** Joystick speed factor for Design-mode position editing.
     *  1.0 = default: Aim palette moves at ~2 m/s stage-space at full deflection;
     *  PanTilt palette traverses ~50% of range per second at full deflection. */
    float joystickSensitivity() const { return m_joystickSensitivity; }
    void  setJoystickSensitivity(float s);

    /** Global joystick deadzone (fraction of half-range, 0..0.4), captured from
     *  the bound HID profile.  Sent on the "joystick" data channel so effect
     *  scripts honour the same deadzone as the device profile. */
    float joystickDeadzone() const { return m_joystickDeadzone; }

    /*********************************************************************
     * Controller axis binding (program-level; shared across all effects)
     *********************************************************************/
public:
    /** Capture next input event as the pan (X) axis. */
    void bindPanAxis();
    /** Capture next input event as the tilt (Y) axis. */
    void bindTiltAxis();
    /** Clear both axis bindings. */
    void clearAxisBindings();

    bool isPanBound()         const { return m_panBound; }
    bool isTiltBound()        const { return m_tiltBound; }

    /** True if a joystick axis is bound AND a controller is connected, i.e. the
     *  follow-spot can actually be driven. False = "nothing plugged in". */
    bool hasFollowSpotInput() const;

    /** What the follow spot is doing, for the indicators (the effect
     *  editor's status line, the rig view's lines to the subject, the Show
     *  Tree's "follow" flag). Main thread. */
    struct FollowSpotStatus
    {
        enum State
        {
            Off,        //!< no follow spot in the Workbench scene or in a running cue
            NoStick,    //!< one is on, but no stick is bound: nothing moves its subject
            Holding,    //!< the stick is bound and centred: the spot holds the subject
            Moving      //!< the stick is moving the subject now
        };
        State state = Off;
        quint32 sceneId = UINT_MAX;     //!< the scene with the follow-spot look
        quint32 paletteId = UINT_MAX;   //!< its follow-spot effect look
        quint32 targetId = UINT_MAX;    //!< the stage target it follows (UINT_MAX: free-fly)
        bool live = false;              //!< from a running cue, not the Workbench
        /** The D-pad's speed step (x0.25 .. x2) on the follow spot's Top Speed. */
        double speed = 1.0;
        /** Say the speed step: it is not x1, or it changed a moment ago. */
        bool speedShown = false;
        /** The beam's size now, as the pad steps it: a Framing (its name
         *  and size, %), else the Width on Subject (cm), else the beam
         *  angle (degrees; 0: the scene's own zoom). */
        int framing = 0;
        double scalePct = 100.0;
        double sizeCm = 0.0;
        double beamDeg = 0.0;
        /** The pad has changed it for this run (Save Positions keeps it). */
        bool padSet = false;
        /** Say the size: the pad changed it, or a moment ago. */
        bool sizeShown = false;
        /** Every head's lens at its widest (+1) or narrowest (-1). */
        int limit = 0;
        /** "Saved: Waist Up at 110%", for a moment after Save Positions. */
        QString saved;
        /** LS held to set the operator's facing (isRecalibratingFacing()). */
        bool settingFacing = false;
        /** "Facing 285°", for a moment after LS's release set it. */
        QString facingSaid;
        /** The same in fewer words, for a narrow footer: "Facing 270°, as it
         *  was", "Facing unchanged: push further". */
        QString facingShort;
        /** Board Q253: a controller tool is working on the follow spot's
         *  own lights, so the spot holds (its sticks zeroed) until the tool
         *  ends or moves off them -- the tool's name ("Venue Focus", "the
         *  walk"); empty when nothing holds it. followSpotHeldText(). */
        QString heldBy;

        bool operator==(const FollowSpotStatus &o) const
        {
            return state == o.state && sceneId == o.sceneId && paletteId == o.paletteId
                   && targetId == o.targetId && live == o.live && speed == o.speed
                   && speedShown == o.speedShown && framing == o.framing && scalePct == o.scalePct
                   && sizeCm == o.sizeCm && beamDeg == o.beamDeg && padSet == o.padSet
                   && sizeShown == o.sizeShown && limit == o.limit && saved == o.saved
                   && settingFacing == o.settingFacing && facingSaid == o.facingSaid
                   && facingShort == o.facingShort && heldBy == o.heldBy;
        }
        bool operator!=(const FollowSpotStatus &o) const { return !(*this == o); }
    };
    FollowSpotStatus followSpotStatus() const { return m_followStatus; }
    /** "Follow spot holds: Venue Focus is working on its lights" (board
     *  Q253): FollowSpotStatus::heldBy in words, for every surface that
     *  shows the follow spot's status (its footer chip, the Look Editor,
     *  the rig view's tip). */
    static QString followSpotHeldText(const QString &tool);
    /** The controller tool running now in the operator's words: "Venue
     *  Focus", "Quick Focus", "Focus This Cue", "Focus This Look", "the
     *  walk"; empty with none. */
    QString toolName() const;
    /** Board Q253: @p universe's pad is the running tool's -- its owner (or
     *  the owner's twin line), or, with no owner yet, a pad with Focus
     *  when it is the only controller here. Its sticks are the tool's;
     *  every other pad's follow spot controls stay the follow spot's. */
    bool isToolsPad(quint32 universe) const;
    /** "Speed ×1.5": the D-pad's speed step, as the indicators say it. */
    static QString followSpotSpeedText(double multiplier);
    /** The follow spot's Top Speed now, metres a second (x1). */
    double followSpotTopSpeed() const;
    /** "Waist Up 110%", "Width 4' 6\"" (Settings > Units) or "Beam 13°",
     *  with " (widest)" / " (narrowest)" at the lens's limit: the follow
     *  spot's beam as the indicators say it. */
    static QString followSpotSizeText(const FollowSpotStatus &st);
    /** "Saved: Waist Up at 110%", "Saved: Width 4' 6\"", "Saved: Beam 13°":
     *  what Save Positions kept, in the footer's words. */
    static QString followSpotSavedText(const FollowSpotStatus &st);
    /** D-pad Right (+1) / Left (-1) while a follow spot plays: open or close
     *  its beam a step for this run -- its Framing Size (ten points), its
     *  Width on Subject (12%, to a whole inch or centimetre) or, with no
     *  size or no subject, its beam angle (a degree or more) -- never past
     *  what the heads' lenses can do. Save Positions keeps it in the look.
     *  False when nothing changed. */
    bool stepFollowSpotSize(int dir);
    /** Save Positions: the pad's change into the look it was made on, one
     *  undo step; false when there was none. */
    bool keepFollowSpotSize();
    /** The step's ratio, and the limits it holds to. */
    static constexpr double kFollowSizeStep = 1.12;
    static constexpr double kFollowSizeMinCm = 10.0;
    static constexpr double kFollowSizeMaxCm = 800.0;
    static constexpr double kFollowBeamMinDeg = 1.0;
    static constexpr double kFollowBeamMaxDeg = 90.0;
    static constexpr double kFollowScaleMinPct = 25.0;
    static constexpr double kFollowScaleMaxPct = 300.0;
    /** The follow spot's motion (the MasterTimer steps it): its settings,
     *  sticks and speed step. Tests reach in here. */
    FollowSpotMover *followSpotMover() const { return m_followMover; }
    /** What the "joystick" data channel carries to effect scripts: the
     *  stick as read, the profile's response, and the follow spot's moving
     *  speed on the stage (vx, vy, metres a second) with the stage centre. */
    QVariantMap joystickData() const;
    /** "Following ES-Witch · moving" and so on: the status in words. */
    QString followSpotStatusText() const;
    /** True if @p palette is a follow-spot effect look. */
    static bool isFollowSpotPalette(const QLCPalette *palette);
    /** True when a scene of the show carries a follow-spot effect look: the
     *  follow spot's own views and fields are offered only then (board Q293,
     *  no switch: it appears once the show uses one). */
    bool showHasFollowSpot() const;
    /** The newest scene playing right now (on its own, a chaser's step or a
     *  collection's member -- a Show Tree cue) that carries a follow-spot
     *  effect look; invalid if none. What the stick drives when nothing is
     *  open in the Workbench. */
    quint32 liveFollowSpotScene() const;

    bool isCapturingPan()     const { return m_capturingPan; }
    bool isCapturingTilt()    const { return m_capturingTilt; }
    bool isBoundFromProfile() const { return m_boundFromProfile; }

    /** Human-readable label for the current pan/tilt binding. */
    QString panAxisLabel()  const;
    QString tiltAxisLabel() const;

    /** Scan all input universes for HID profiles with pan/tilt slots and
     *  auto-bind them.  Called after followspot activation and after workspace
     *  load.  Emits axisBindingChanged() if anything was bound. */
    void autoBindFromProfile();

    /** Bind the follow spot's stick to the controller patched as an input
     *  (its HID profile's pan/tilt slots, else its left stick's roles), or
     *  unbind it when none is. A stick bound by hand (bindPanAxis()) stays.
     *  Called on load, whenever a controller comes, goes or is patched, and
     *  once a second while a follow spot is on without one. */
    void refreshStickBinding();

    /** The bound stick's controller in a few words ("DUALSHOCK 4",
     *  "DualSense", "Xbox"); empty with none. */
    QString followSpotStickName() const;

    bool isShowLocked() const;
    void setShowLocked(bool locked);

    quint32 routeProgrammerEdit(quint32 fid, quint32 ch, uchar value);
    int rerouteProgrammerValues();
    QSet<quint32> editedSceneIds() const;

    /*********************************************************************
     * Look-level routing (palette-aware, scene/palette-focused)
     *********************************************************************/
public:
    /** Called by ProgrammingManager when a scene is loaded into the canvas.
     *  Sets the "focused scene" for look-level routing. */
    void setFocusedScene(quint32 sceneId);
    /** Seed the stage-aim/pin from the scene's Aim target (if any), emitting
     *  followSpotPinChanged so the pin appears on the target. */
    void seedStageAimFromScene(quint32 sceneId);

    /** Called by ProgrammingManager when a specific palette (look) is
     *  selected or deselected in the canvas. When valid, slider edits
     *  target ONLY that palette; when invalidId() any matching palette
     *  in the focused scene is eligible. */
    void setFocusedPalette(quint32 paletteId);

    /** Try to route a parameter slider edit at the palette (look) level.
     *  @param qlcChannelGroup  QLCChannel::Group value (Pan, Tilt, Intensity…)
     *  @param groupIndex       0 for primary, 1 for secondary (e.g. Zoom vs Focus)
     *  @param rawValue         0–255 DMX byte from the slider
     *  @return  owning scene id on success, Function::invalidId() to fall through
     *           to the normal per-fixture DMX path. */
    quint32 routeProgrammerEditByChannelType(int qlcChannelGroup, int groupIndex, uchar rawValue);

    Doc::PadMode padMode() const;
    void setPadMode(Doc::PadMode mode);
    quint32 activeProgrammerGroup() const;

    /** Fixture Studio Phase 3 (docs/design/FIXTURESTUDIO_DESIGN.md): rebuild a composite
     *  FixtureGroup from the source groups recorded in its per-head sub-group
     *  provenance tags. Re-pulls each source group's CURRENT layout as a
     *  horizontal block; blocks are ordered by the X of the studio group bound
     *  to each source (falling back to their present left-to-right order in the
     *  composite), so a wipe across the composite sweeps the stage. The cell
     *  matrix is the only thing touched — this is the on-command half of the
     *  snapshot model; the live variant re-runs this on FixtureGroup::changed().
     *  Returns the number of source blocks rebuilt (0 if @p destGid has no
     *  provenance tags / is not a composite). */
    int rebuildCompositeGroup(quint32 destGid);

    QSet<quint32> programmerSubSelection() const;
    bool isInProgrammerSubSelection(quint32 fid) const;
    void toggleInProgrammerSubSelection(quint32 fid);
    void clearProgrammerSubSelection();

    bool hasProgrammerValues() const;
    QHash<quint32, QHash<quint32, uchar>> programmerValues() const;
    void revertProgrammer();

signals:
    /** Emitted whenever the programmer selection changes. */
    void programmerSelectionChanged();
    /** View + Menu (Back + Start) tapped together on the controller in
     *  the Tools role while Focus mode is off: the UI opens it. */
    void focusModeRequested();
    /** Focus mode, Focus calls or Refine has something to say to the
     *  operator on stage (the UI's voice reads it). */
    void operatorAnnounce(const QString &text, int priority = ControllerScheme::WherePriority);
    void operatorFeedbackChanged(ControllerScheme::Feedback feedback);
    void voiceDetailChanged(ControllerScheme::VoiceDetail detail);
    void padLightChanged(const QColor &colour);
    void padTriggersChanged();
    void padRumbled(int pulses, int lengthMs);
    /** A controller came or went, or its profile changed: ask
     *  focusController() again. */
    void focusControllerChanged();
    /** The controller the tools read went away mid-tool (true) or came
     *  back (false). */
    void controllerLost(bool lost);
    /** The freeze chord: holding (true) or released. */
    void holdingChanged(bool holding);
    /** While Focus mode runs on the controller: a control by gamepad role
     *  moved -- 0 or 1 for a button, 0..1 (0.5 centred) for a stick axis --
     *  so the panel can show it. */
    void focusControllerInput(int role, float value);
    /** Emitted when highlight active state changes. */
    void highlightActiveChanged(bool active);
    /** Emitted when the parked-fixtures set changes. */
    void parkChanged();
    /** Emitted when a pan or tilt axis binding is captured or cleared. */
    void axisBindingChanged();
    /** Emitted when a controller button with a named action is pressed.
     *  Action values: "chaser_step_forward", "chaser_step_back",
     *  "followspot_toggle", "highlight_toggle", "programmer_clear". */
    void buttonActionTriggered(const QString &action);
    /** Emitted whenever the programmer-values map transitions between
        empty and non-empty. */
    void programmerDirtyChanged(bool dirty);
    /** Emitted when padMode() changes. */
    void padModeChanged(Doc::PadMode mode);
    /** Emitted whenever programmerSubSelection() changes. */
    void programmerSubSelectionChanged();
    /** Emitted when the show-mode lock changes. */
    void showLockedChanged(bool locked);
    /** Emitted each time the bound pan/tilt axes carry new values.
     *  @p pan and @p tilt are normalised 0.0–1.0 (centre = 0.5). */
    void joystickUpdated(float pan, float tilt);
    /** Emitted by applyDesignJoystick() after it successfully writes
     *  pan/tilt values (to scene or to a PanTilt palette).  The UI uses
     *  this to enable the Save button. */
    void designPositionWritten();
    /** Save Positions wrote the pad's beam size into follow-spot look
     *  @p paletteId: an editor showing it shows the new values. */
    void followSpotLookKept(quint32 paletteId);

    /** Emitted whenever the followspot beam position changes in Design mode.
     *  @p visible is false when no floor position is computable (hide pin).
     *  @p xMeters, @p yMeters give the floor XY in metres (stage space). */
    void followSpotPinChanged(bool visible, float xMeters, float yMeters);

    /** The follow spot's status changed (see followSpotStatus()). */
    void followSpotStatusChanged();

    /** Where the operator stands changed: set, recalibrated from the pad,
     *  another stick bound, another venue applied, a show loaded. */
    void followSpotOperatorChanged();

    /** Emitted when joystick sensitivity changes. */
    void joystickSensitivityChanged(float s);

private slots:
    /** Maintain m_runningScenes as functions start / stop. */
    void slotProgrammerFunctionStarted(quint32 fid);
    void slotProgrammerFunctionStopped(quint32 fid);
    /** Sync highlight / followspot fixtures when selection changes. */
    void slotSyncEffectFixtures();
    /** Route controller input to the joystick data channel and JS effect palettes. */
    void slotControllerInputChanged(quint32 universe, quint32 channel,
                                    uchar value, const QString &key);
    /** Re-centre the joystick and re-seed the aim/pin when the app mode changes. */
    void slotDocModeChanged(Doc::Mode mode);
    /** A fixture's rig assignment changed (mounting / pan-zero facing / truss) —
     *  re-resolve live Aim looks so the new geometry shows immediately. */
    void slotRigPropsChanged(quint32 fid);

private:
    /** Tell the keep-alive who needs the controller and how it is. */
    void refreshControllerKeepAlive();
    void connectControllerInput();
    /** A stick found on a patched input. */
    struct Stick
    {
        bool pan = false, tilt = false;
        quint32 universe = 0, panChannel = 0, tiltChannel = 0;
        float deadzone = 0.05f;
    };
    Stick findStick() const;
    /** True if the bound stick's controller is patched now. */
    bool stickPatched() const;
    /** refreshStickBinding() once the burst of changes has settled. */
    void scheduleStickRefresh();
    QTimer *m_stickRefreshTimer = nullptr;
    /** When the stick was last looked for. */
    QElapsedTimer m_stickRetryClock;
    /** Push pan/tilt binding into any followspot.js palette so EffectScriptRunner
     *  routes values to them via its normal universe/channel mechanism. */
    void updateFollowspotJsBindings();
    QString axisLabel(quint32 universe, quint32 channel) const;

    /** Fill in defaultName / defaultPath for each bucket (category- and
        group-derived names, with collision-avoiding numeric suffix).
        Shared by proposedSaveBuckets() and splitBucketByGroup(). */
    void finalizeSaveBuckets(QList<Doc::SaveBucket> &buckets) const;

    /** Build a QLCPalette capturing a bucket's look (Color/Dimmer/
        PanTilt/Gobo/Shutter, derived from category + channel groups).
        Returns a heap palette owned by the caller (NOT yet added to the
        Doc), or NULL when the bucket can't be expressed as one palette
        (e.g. a mixed Special bucket) — caller then bakes per-fixture. */
    QLCPalette *buildPaletteFromBucket(const Doc::SaveBucket &bucket) const;

    /** Palette-aware live editing. When the whole of a running group
        scene's group(s) is selected (no pad sub-selection), a live edit
        to a channel that scene drives via a palette updates the PALETTE
        (so the whole group follows) instead of becoming a per-channel
        override. Returns the scene id if it took the edit, else
        invalidId (caller falls through to per-channel routing). */
    quint32 tryRoutePaletteEdit(quint32 fid, quint32 ch, uchar value,
                                const QList<Scene*> &candidates);

    /** True iff the current programmer selection is exactly the union of
        @p groups' fixtures (i.e. the user is editing the whole group). */
    bool selectionCoversGroups(const QList<quint32> &groups) const;

    enum PaletteEditOutcome {
        PaletteCantDerive,   //!< type not back-derivable from a channel edit (e.g. Pan/Tilt)
        PaletteUnchanged,    //!< derivable but value already matches
        PaletteChanged       //!< palette value updated
    };
    /** Push a live channel edit into @p pal's value where the palette
        type can be back-derived (Color from the composite programmer
        color; Dimmer/Gobo/Shutter from the raw value). */
    PaletteEditOutcome updatePaletteForEdit(QLCPalette *pal, uchar value);

private:
    Doc *m_doc;

    /**
     * Guards every container below that is shared across the thread boundary:
     * the selection, the programmer values, the edited-scene set + snapshots,
     * and the running-function lists.
     *
     * Two threads reach this class. VCSlider::writeDMXLevel/writeDMXParameter
     * run on the MasterTimer (DMX) thread and call routeProgrammerEdit() and
     * programmerSelection(); MasterTimer::functionStarted/Stopped are wired
     * DirectConnection so those slots run on the DMX thread too. Everything
     * else (Save, Revert, the Programming tab, the pads) is the GUI thread.
     *
     * Recursive because the DMX-side entry points nest: routeProgrammerEdit()
     * → tryRoutePaletteEdit() → beginSceneEdit() → isProgrammerDirty().
     *
     * Lock order is always ProgrammerController → Scene. Scene::write() takes
     * only its own m_valueListMutex and never calls back in here, so there is
     * no inversion.
     */
    mutable QRecursiveMutex m_stateMutex;

    QList<quint32> m_programmerSelection;
    QSet<quint32> m_programmerSelectionLookup;
    PickPlace m_pickPlace = PickedElsewhere;
    LightsAsGroup *m_lightsAsGroup = nullptr;
    QColor m_programmerColor;
    QHash<quint32, QHash<quint32, uchar>> m_programmerValues;
    /** One lazily-created fader per universe, reused across writeChannelLive()
     *  calls (mirrors VCSlider's own m_fadersMap) — keyed by universe id. */
    QHash<quint32, QSharedPointer<GenericFader>> m_liveFadersMap;
    /** Most-recently-started running Scene fids, oldest → newest.
        routeProgrammerEdit walks this in reverse for LTP routing. */
    QList<quint32> m_runningScenes;
    /** Most-recently-started running Chaser fids, oldest → newest.
        stepCurrentChaser drives the last entry. */
    QList<quint32> m_runningChasers;
    /** Most-recently-started running Collection fids. Used for the
        Save dialog's "add to running collection" sugar. */
    QList<quint32> m_runningCollections;
    /** Owns the per-tick flasher DMXSource for fixture flash-to-identify. */
    ProgrammerFlasher *m_programmerFlasher = nullptr;
    /** Persistent highlight DMXSource — holds selected fixtures at white. */
    HighlightEffect *m_highlightEffect = nullptr;
    bool m_highlightActive = false;
    /** Focus mode: see focusSession(). */
    FocusSession *m_focusSession = nullptr;
    FocusCalls *m_focusCalls = nullptr;
    FixtureGroupUsage *m_groupUsage = nullptr;
    FocusCallCue *m_focusCallCue = nullptr;
    ControllerScheme::Feedback m_feedback = ControllerScheme::BothFeedback;
    ControllerScheme::VoiceDetail m_voiceDetail = ControllerScheme::StandardVoice;
    /** RS: a tap says the light, a hold changes the feedback. */
    ControllerScheme::LongPress m_sayHold;
    /** Refine: A went down while View was held (View + A, Q118). */
    bool m_viewChord = false;
    /** RS went down with View held (View + RS: how many are not saved). */
    bool m_rsChord = false;
    /** Both stick clicks (the freeze chord, Q140): LS acts on its release
     *  unless RS came while it was held, and the other way round. */
    bool m_stickChord = false;
    /** View + LS: Centre Sticks (a worn stick's rest learnt again); LS's
     *  release then does nothing of its own. */
    bool m_centreChord = false;
    bool m_holding = false;
    /** Hold A: save all / keep; hold B: back to the last save (Q126). */
    ControllerScheme::LongPress m_holdA { ControllerScheme::keepAllHoldSeconds() };
    /** The head the first bumper of a pair stepped from (both bumpers). */
    quint32 m_bumperFrom = 0xFFFFFFFF;
    ControllerScheme::LongPress m_holdB;
    /** Hold A answering "Still at <venue>?" yes (board Q230). */
    ControllerScheme::LongPress m_holdVenueA { ControllerScheme::keepAllHoldSeconds() };
    /** FOCUS (PadRun rule 6): LT is the exit chord's safety too, so its
     *  step back a call goes on its release, and not when Menu was
     *  pressed while it was held (or held as it went down). */
    ControllerScheme::TriggerButton m_focusLt;
    bool m_focusLtChord = false;
    QColor m_padLight;
    PadTriggers::State m_padTriggers;
    bool m_padTriggersSent = false;
    /** Where the triggers were last sent (as m_padLightTarget). */
    quint32 m_padTriggersTarget = UINT_MAX;
    /** The pad whose input is being handled now (UINT_MAX: none). */
    quint32 m_actingUniverse = UINT_MAX;
    /** What the pad hears while Assign to Control… is open. */
    AssignInputGate m_assignGate;
    int m_padRumbles = 0;
    /** To @p universe's pad (UINT_MAX: statePad(), else the tools' pad,
     *  focusController(); kAllPads: every pad, once each). */
    void sendPadFeedback(const QVariantMap &params, quint32 universe = UINT_MAX);
    /** Where the light was last sent: one pad (PadRun::lightUniverse()),
     *  every pad (kAllPads, the stop) or the tools' pad (UINT_MAX). */
    quint32 m_padLightTarget = UINT_MAX;
    void refreshPadLight();
    /** A hold came round on the controller tick. */
    void heldTick(double dt);
    /** Safety (the gaps review): the controller the tools read is gone or
     *  back. Gone: freezeController(), and "Controller lost. Lights held.";
     *  back: "Controller back." -- both important (always said). */
    void checkControllerPresence();
    /** Let go of everything the controller held: the sticks centred, the
     *  A/B/RS holds and a D-pad repeat reset, no button held. */
    void freezeController();
    /** A tool just started: "No controller connected. Using the keyboard."
     *  when there is none (important: said in every feedback setting). */
    void sayNoController();
    bool m_padPresent = false;
    quint32 m_ownerUniverse = 0xFFFFFFFF;
    /** The owner's identity (ControllerJobs) when it took the tools: the
     *  line it was on gone, its twin line still here takes them on
     *  (padLost()) -- the gone line can no longer say whose it was. */
    QString m_ownerIdentity;
    /** Another line, still patched, of the pad @p identity names (one
     *  pad listed twice); UINT_MAX: none. */
    quint32 twinLineOf(const QString &identity, quint32 except) const;
    /** Nobody is using the controller tools (no tool running, no venue
     *  being named; a focus cue that only waits holds no owner). */
    void releaseOwnerIfIdle();
    /** Said once until it changes: what keeps the rig from showing it. */
    QString m_lastRigProblem;
    void checkRigOutput(quint32 fid);
    bool m_padLost = false;
    VenueCorrections *m_venues = nullptr;
    RefineSession *m_refineSession = nullptr;
    BoardCueEdit *m_boardCueEdit = nullptr;
    PadRun *m_padRun = nullptr;
    ControllerJobs *m_controllerJobs = nullptr;
    /** See controllerKeepAlive(). */
    ControllerKeepAlive *m_keepAlive = nullptr;
    /** Asks the controller how it is while it is wanted: a plugin does not
     *  announce every change (a GameController claim, a refused open). */
    QTimer *m_keepAliveTimer = nullptr;
    /** When the joystick tick last ran, for Focus mode's dt. */
    QElapsedTimer m_joyTickClock;
    /** Controller buttons held, by gamepad role, for the chords (View +
     *  Menu, View + LS, ...) -- per pad: one pad's View and another's Menu
     *  are no chord (review of 0.4.11's jobs). Read and written for the pad
     *  whose input is handled (pad, set by routeFocusInput()). */
    struct HeldRoles
    {
        QHash<quint32, QSet<int>> pads;
        quint32 pad = 0;
        void insert(int role) { pads[pad].insert(role); }
        void remove(int role)
        {
            auto it = pads.find(pad);
            if (it != pads.end())
                it->remove(role);
        }
        bool contains(int role) const { return pads.value(pad).contains(role); }
        void clear() { pads.clear(); }
    };
    HeldRoles m_heldRoles;
    /** Per pad universe, the device last seen behind its patch: the
     *  plugin and its QLCIOPlugin::inputDeviceId() (0: not known). */
    QHash<quint32, QPair<QString, quint64>> m_padDevices;
    /** Per pad universe, the buttons seen down since its device was new:
     *  a release with none seen is ignored. */
    QHash<quint32, QSet<int>> m_seenDown;
    /** @p role is seen down on another line of @p universe's pad (one
     *  identity, PadRun::sameController()): this event is its copy. */
    bool downOnTwinLine(quint32 universe, int role) const;
    /** Universes whose plugin gave no device id when last asked: not asked
     *  on every value (cleared by a patch or configuration change). */
    QSet<quint32> m_noDeviceId;
    QPair<QString, quint64> padDevice(quint32 universe) const;
    /** After a plugin's configuration changed: a pad patch whose device id
     *  changed (replaced, or another shifted onto its line) is a pad lost
     *  and a new one -- what the old one read is delivered first. */
    void checkPadDevices();
    /** The pad on @p universe is gone (unplugged, re-patched to another
     *  device, or another device behind its patch): as an unplug. */
    void padLost(quint32 universe);
    float m_fineNormX = 0.5f, m_fineNormY = 0.5f;
    /** The follow spot's fine stick, per pad and per axis (review 0.4.10
     *  verify, H-A): universe -> its last X and Y readings (0..1). The
     *  fine stick the follow spot uses (m_fineNormX/Y) is the SUM of the
     *  deflections of the pads that have the Follow spot job, clamped to a
     *  full push: two pads trimming at once add, and one pad's resting
     *  noise never hides another's held push. A pad that loses the job,
     *  goes or is rebound takes only its own share away. */
    QHash<quint32, QPointF> m_finePads;
    /** The pad whose LS began the facing push (UINT_MAX: none). */
    quint32 m_recalUniverse = UINT_MAX;
    /** The share @p universe's fine stick is kept under: the pad's own, or
     *  its twin line's when the same pad is seen twice (one identity), so
     *  one physical stick is one share, never two (board Q253). */
    quint32 fineSlot(quint32 universe) const;
    /** m_fineNormX/Y from m_finePads. */
    void combineFineSticks();
    /** The tool's own sticks (board Q253): what the tool's pad pushes, kept
     *  apart from the follow spot's (m_panNorm, m_tiltNorm, m_fineNormX/Y),
     *  so another pad steering the spot beside a tool and the tool's pad
     *  never write into each other. */
    float m_toolPanNorm = 0.5f, m_toolTiltNorm = 0.5f;
    float m_toolFineX = 0.5f, m_toolFineY = 0.5f;
    void centreToolSticks();
    /** A board inside a layer (X-Touch ▼, docs/features/control-surfaces.md
     *  "Aim with a game pad"): with no tool and no follow spot, a pad with
     *  the Focus job aims there in Design. @p universe's pad, now. */
    bool boardAims(quint32 universe) const;
    /** The sticks' share of a tick into BoardCueEdit::aim(). */
    void boardAimTick(double dt);
    /** The pad's sticks while a board aims ([0] coarse, [1] fine; x, y). */
    float m_boardStick[2][2] = { { 0.5f, 0.5f }, { 0.5f, 0.5f } };
    /** Degrees not yet sent (aim moves in hundredths). */
    float m_boardCarry[2] = { 0.0f, 0.0f };
    /** A refusal said for this push: said again only once the sticks have
     *  been back to centre. */
    bool m_boardAimRefused = false;
    /** Board Q253: a stick axis of the follow spot's that was deflected
     *  when the spot stopped taking it (a tool's hold on its lights, its
     *  pad becoming the tool's) moves nothing until it has been back to
     *  centre once -- a stick held through the change never jumps the
     *  spot. Coarse pan / tilt, and each pad's fine axes by its share
     *  (fineSlot() << 1 | axis). */
    bool m_panLatched = false, m_tiltLatched = false;
    QSet<quint64> m_fineLatched;
    /** Inside the follow spot's deadzone. */
    bool spotStickCentred(float norm) const;
    /** A follow spot stick axis read while the spot does not take it:
     *  deflected, it is latched; centred, let go. */
    void noteSpotAxis(quint32 universe, int role, bool pan, bool tilt, float norm);
    /** The bound stick's reading, as the follow spot takes it (the latch
     *  first). */
    void takeSpotStick(bool pan, float norm);
    /** The follow spot lets go of what @p universe's pad (UINT_MAX: every
     *  pad) pushed and latches what was deflected (board Q253). @p stick:
     *  the bound stick too. */
    void zeroAndLatchSpot(quint32 universe, bool stick);
    /** The lights the running tool works on now (board Q253): the venue
     *  focus's call, Quick Focus's list, Focus This Cue's or Look's whole
     *  cue or scenes, the walk's layer -- worked out again only when the
     *  tool, its call, cue or layer changes (m_toolLightsKey), never every
     *  tick. The follow spot's own lights likewise, by its scene (and
     *  again every second, for a scene edited meanwhile). */
    struct ToolLightsKey
    {
        int kind = 0;               ///< 0 none, 1 FocusSession, 2 RefineSession
        int generation = 0;         ///< a session started again
        int index = -1;             ///< the venue focus's call
        int count = 0;              ///< its heads, or the cue's layers
        quint32 id = UINT_MAX;      ///< Refine's cue
        quint32 layer = UINT_MAX;   ///< the walk's layer
        bool operator==(const ToolLightsKey &o) const
        {
            return kind == o.kind && generation == o.generation && index == o.index
                   && count == o.count && id == o.id && layer == o.layer;
        }
    } m_toolLightsKey;
    int m_toolGeneration = 0;
    QSet<quint32> m_toolLights;
    QSet<quint32> m_spotLights;
    quint32 m_spotLightsScene = UINT_MAX;
    int m_spotLightsTicks = 0;
    /** The tool's name when it works on the follow spot's lights in scene
     *  @p sceneId (empty: it does not, or no tool runs). @p tick: the
     *  controller tick (the spot's own lights are looked at again now and
     *  then). */
    QString toolOnSpotLights(quint32 sceneId, quint32 targetId, bool tick);
    /** The running tool's lights, targets and name, worked out again when
     *  it changed (and with @p tick once a second); false with no tool. */
    bool refreshToolSets(bool tick);
    /** The stage targets the tool's live looks aim at (its calls' and
     *  references', its cue's or layer's Aim looks): the follow spot
     *  moving its subject @p targetId moves those lights (review of Q253). */
    QSet<quint32> m_toolTargets;
    int m_toolLightsTicks = 0;
    /** toolName() as of the last change of the tool (not a tr() a tick). */
    QString m_toolNameCached;
    /** The hold the follow spot is under now (m_followStatus.heldBy as it
     *  will be): from no hold to one, everything pushed on it is let go
     *  and latched and it stops at once. */
    void syncSpotHold(const QString &tool);
    QString m_spotHeldBy;
    /** A tool started or another pad took it: the follow spot lets go of
     *  (and latches) what the tool's pad had pushed on it. */
    void syncSpotToolPad();
    bool m_spotSeenActive = false;
    quint32 m_spotSeenOwner = UINT_MAX;
    int m_spotSeenGeneration = 0;
    /** Every pad's fine stick centred (a tool, a mode change, a hold). */
    void centreFineSticks();
    /** The follow spot lets go of what @p universe's pad left it (UINT_MAX:
     *  every pad's): the stick, the fine stick, a facing push -- centred, so
     *  nothing drifts on with no hand on it (review 0.4.10, H2). Called
     *  when a pad loses the Follow spot job, and whenever the binding
     *  changes (job, rebind, Bind by hand, unplug). @p stick: the bound
     *  stick too; else only the fine stick and the facing push. */
    void letGoOfFollowSpotInputs(quint32 universe, bool stick);
    /** The touchpad (Q170), read on the controller tick. */
    TouchpadGesture m_touch;
    /** A two-finger drag does one thing, chosen by its first move: 0
     *  nothing yet, 1 zoom, 2 focus. */
    int m_touchAxis = 0;
    /** What the touchpad moved that is too small to send yet: pan, tilt,
     *  beam degrees, focus. */
    float m_touchCarry[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    void applyTouch();
    /** The sessions' pad family, from focusController(). */
    void refreshPadFamily();
    /** The gamepad role of an input channel, from its device profile. */
    int controllerRole(quint32 universe, quint32 channel) const;
    /** The plugin's answer now, for the device on the patch's line. */
    int liveControllerRole(quint32 universe, quint32 channel) const;
    /** Each universe's roles by channel, learnt while its device is known
     *  (controllerRole() reads them): a value delivered after the device
     *  went is read with its own layout (round-6 review). */
    static constexpr quint32 kRoleMapChannels = 128;
    mutable QHash<quint32, QVector<int>> m_roleMaps;
    void learnRoles(quint32 universe) const;
    /** Learn @p universe's roles again now (UINT_MAX: every universe
     *  learnt so far), from the device on its line now. */
    void forgetRoles(quint32 universe);
    /** Focus mode's share of slotControllerInputChanged(). True if it took
     *  the event. @p knownRole: controllerRole() if already worked out. */
    bool routeFocusInput(quint32 universe, quint32 channel, uchar value, int knownRole = -1);
    /** Centre Sticks on the controller patched to @p universe (View + LS):
     *  its plugin learns where its sticks rest once they are let go. */
    void centreSticks(quint32 universe);
    /** Persistent park DMXSource — holds parked fixtures at captured values. */
    ParkEffect *m_parkEffect = nullptr;
    /** Persistent mark DMXSource — pre-positions dark fixtures (non-intensity). */
    MarkEffect *m_markEffect = nullptr;
    /** Automatic move-in-black planner (look-ahead → marks). */
    MarkPlanner *m_markPlanner = nullptr;
    // Controller axis binding (program-wide)
    quint32 m_panUniverse = 0,  m_panChannel  = 0;
    quint32 m_tiltUniverse = 0, m_tiltChannel = 0;
    bool m_panBound  = false;
    bool m_tiltBound = false;
    float m_panNorm  = 0.5f;   // last normalised pan value (0-1, centre=0.5)
    float m_tiltNorm = 0.5f;   // last normalised tilt value
    bool m_boundFromProfile = false; // true when binding came from autoBindFromProfile()
    bool m_capturingPan  = false;
    bool m_capturingTilt = false;
    bool m_controllerInputConnected = false;

    /** Show-mode safety lock. */
    bool m_showLocked = false;
    /** Scenes whose values have been mutated by the programmer
        since the edit began. Deliberately SURVIVES a save: saving writes the
        edits to disk, it does not end the edit session, so Revert still works
        afterwards and you can save your work and still change your mind. The
        status chip distinguishes the two (red while the document is dirty,
        grey "saved, revertable" once it is not) rather than this set being
        cleared to make the chip look right. */
    QSet<quint32> m_editedScenes;
    /** Pre-edit snapshot per scene: captured the first time a scene becomes
        "edited" so Revert can restore it. Revert goes through Scene::clear(),
        which drops the palette/fixture/group bindings as well as the baked
        values, so the snapshot has to carry all of them — and the palettes'
        own values too, since a palette-routed edit mutates the shared
        QLCPalette in place rather than the scene. */
    QHash<quint32, SceneSnapshot> m_sceneSnapshots;
    /** Current pad-grid mode (default Off). */
    Doc::PadMode m_padMode = Doc::PadModeOff;
    /** Per-fixture refinement within the active programmer group. */
    QSet<quint32> m_programmerSubSelection;

    /** Scene currently shown in the Programming canvas (invalidId when none). */
    quint32 m_focusedSceneId = Function::invalidId();
    /** Specific palette selected in the canvas look list (invalidId = any). */
    quint32 m_focusedPaletteId = QLCPalette::invalidId();

    // Design-mode stage-space joystick state (Aim palette path)
    float m_stageAimX = 0.0f;
    float m_stageAimY = 0.0f;
    bool  m_stageAimValid = false;   // true once initialized from target this drag
    float m_joystickSensitivity = 1.0f;
    float m_joystickDeadzone    = 0.05f;  // from HID profile; default matches followspot.js

    /* In Operate, and for a running cue's follow spot, the stick only FLIES
       the target (StageTarget::fly()): the heads converge on the moving spot
       and the show is never written, so nothing has to be put back. This
       holds which targets are in the air, to land them. */
    quint32 m_flightTarget = UINT_MAX;  ///< lands when the follow that took it up ends
    void setFlightTarget(quint32 target);
    /** Flown by a cue's start (Blocking::startCue()) and followed by nothing
     *  since, two looks running: a cue gone by before it was seen. They land. */
    void landStrays();
    QSet<quint32> m_strays;             ///< ... at the last look
    QSet<quint32> m_flights;            ///< every one, a Persist look's left up too
    Doc::Mode m_flightMode = Doc::Design;   ///< the mode the last one took off in
    /** The stick may fly @p target from here on, until the follow ends. */
    void takeUp(quint32 target);
    /** Whether the stick on @p scene flies its target, or places it in the show. */
    bool stickFlies(const Scene *scene) const;
    /** m_flightTarget back where the show has it, at once. */
    void landFollowed();
    /** Every flight, over a second, and every place a follow spot left its
     *  subject at: a run starts with them where the show has them. */
    void landLeftFlights();
    /** A cue, or an edit, put a target somewhere else than it was flown
     *  from: the show has the say, and that flight is over. */
    void landOverruledFlights();
    /** Every playing scene that aims at @p target aims again, over @p fadeMs. */
    void reaimLiveAt(quint32 target, uint fadeMs = 0);
    /** Seed the stage aim from @p sceneId's Aim target; @p transient: it is
     *  flown until the follow ends (Run, or a live cue). */
    void seedStageAim(quint32 sceneId, bool transient);

    /** The scene the stick drives: the Workbench's, or else the running
     *  cue's follow spot (seeding / restoring its target as that changes). */
    Scene *joystickScene();
    /** True if scene @p sceneId has a follow-spot effect look. */
    bool hasFollowSpotLook(quint32 sceneId) const;
    /** The running cue's follow-spot scene the stick drives while nothing is
     *  open in the Workbench (invalid: none). Its target moves transiently. */
    quint32 m_liveFollowSceneId = UINT_MAX;
    /** Its follow-spot look and the target it follows. */
    quint32 m_liveFollowPalette = UINT_MAX;
    quint32 m_liveFollowTarget = UINT_MAX;
    /** The running cue's follow spot ends (or the stick goes to the
     *  Workbench, @p next invalid): it carries on into @p next when that
     *  follows the same target (the layer tracks), and nothing moves unless
     *  that cue itself puts the target somewhere else; else
     *  a Persist look keeps its subject where it was driven, and any other
     *  glides it back (startRestoreGlide()). True when it carried on. */
    bool endLiveFollow(quint32 next);
    /** The follow-spot look and the target of @p scene (UINT_MAX: none). */
    void followOf(const Scene *scene, quint32 &palette, quint32 &target) const;
    /** The scenes playing now, newest first (as routeProgrammerEdit() reads them). */
    QList<Scene *> liveScenes() const;
    /** A subject going back where the show has it now: over the cue's fade,
     *  never in one step. Advanced one stick tick (20 ms) at a time. */
    struct RestoreGlide
    {
        bool active = false;
        quint32 targetId = UINT_MAX;
        QVector3D from;
        int flight = 0;         ///< StageTarget::flight(): another began, and it is over
        int ms = 0;
        int elapsedMs = 0;
    } m_glide;
    void startRestoreGlide();
    /** Whether the stick may move Aim subject @p target now, and where: see
     *  the .cpp. */
    bool stickMayMove(const Scene *scene, StageTarget *target);
    /** The stick's move, taken back and recorded in its cue (one step). */
    void commitStickMove();
    struct StickMove
    {
        quint32 cue = UINT_MAX;         ///< the cue it is recorded in
        quint32 target = UINT_MAX;
        quint32 set = 0;                ///< the blocking it moves in meanwhile
        StageTarget::Blocked before;    ///< ... as it was there
        QVector3D home;
        bool toHome = false;            ///< it moves the home, not a cue
        bool moved = false;
        QElapsedTimer rest;             ///< since it last moved
    };
    StickMove m_stickMove;
    bool m_stickRefused = false;
    void advanceRestoreGlide();
    /** The fade of the cue going on now (its chaser step's fade in), at
     *  least 500 ms, so no subject jumps. */
    int liveCueFadeMs() const;
    /** Ticks since the running scenes were last searched (10 Hz scan). */
    int m_liveFollowScanTicks = 0;
    quint32 m_liveFollowScanResult = UINT_MAX;
    /** When the stick last moved the follow spot (Moving, for a moment after). */
    QElapsedTimer m_followMovedClock;
    /** The follow spot's motion, stepped once a DMX frame on the MasterTimer. */
    FollowSpotMover *m_followMover = nullptr;
    /** When the D-pad last stepped the follow spot's speed (said for a moment). */
    QElapsedTimer m_followSpeedClock;
    QElapsedTimer m_followSizeClock;    ///< the last D-pad size step
    QElapsedTimer m_followSavedClock;   ///< the last Save Positions that kept a size
    QString m_followSaved;              ///< what it kept, in words
    int m_followLimit = 0;              ///< the lens limit the last step reached
    int m_followSizeScanTicks = 0;      ///< ticks until the size is looked up again
    bool m_followSizeDirty = true;      ///< the pad or a save changed it: look now
    /** Follow-spot look @p look as it plays (and the pad's change); false
     *  when it doesn't play (the look's own then, no pad). */
    bool followSpotLook(quint32 look, FollowSpotFraming::Look &l, FollowSpotFraming::Pad &pad) const;
    static FollowSpotFraming::Mode followSpotMode(const FollowSpotFraming::Look &l, quint32 targetId);
    void fillFollowSpotSize(FollowSpotStatus &st) const;
    QList<Fixture *> followSpotZoomHeads(const Scene *scene) const;
    int followSpotLensLimit(const Scene *scene, quint32 targetId, const FollowSpotFraming::Look &l,
                            const FollowSpotFraming::Pad &pad, double beamDeg) const;
    /** The free-fly velocity last sent to the effect (it is sent while it moves). */
    bool m_followVelocitySent = false;
    /** The feel of @p scene's follow spot (its look's Top Speed, Fine
     *  Stick and Response Curve), or a plain Aim look's (Jog speed). */
    void applyFollowSpotSettings(Scene *scene);
    /** The sticks as the follow spot's motion takes them. */
    void applyFollowSpotSticks();
    /** Free-fly: the effect hears how fast it is to fly. */
    void publishFollowSpotVelocity();
    /** A follow spot on and no tool: the right stick is its fine stick and
     *  D-pad Up/Down step its speed. True if it took the event. */
    bool followSpotTakes(quint32 universe, quint32 channel, int role, uchar value);
    FollowSpotStatus m_followStatus;
    /** The operators set, by (venue, stick); empty names: none / any. */
    QMap<QPair<QString, QString>, FollowSpotOperator> m_operators;
    /** Turn the stick for the operator in force now; emits followSpotOperatorChanged on a change. */
    void applyFollowSpotOperator();
    FollowSpotOperator m_operatorApplied;
    bool m_recalHeld = false;           ///< LS held to set the facing
    QElapsedTimer m_facingSaidClock;    ///< when LS's release last set (or kept) it
    QString m_facingSaid;               ///< what it said, in words
    QString m_facingShort;              ///< ...and in fewer
    QString m_lastStickName;            ///< the stick there was (followSpotOperatorStick())
    double m_recalX = 0.0;              ///< ...the furthest push seen, x right
    double m_recalY = 0.0;              ///< ...and up
    /** LS released: the facing from the push. */
    void finishFacingRecalibration();
    /** Work out m_followStatus for @p scene; emit followSpotStatusChanged on a change. */
    void updateFollowSpotStatus(Scene *scene);


    /** 50 Hz driver so a held joystick keeps integrating (smooth velocity move). */
    QTimer *m_designJoyTimer = nullptr;


private:
    /** Map an QLCChannel::Group to the QLCPalette::PaletteType that represents it.
     *  Returns QLCPalette::Undefined for channel groups that have no palette type. */
    static QLCPalette::PaletteType channelGroupToPaletteType(int qlcChannelGroup);

    /** True iff a palette of the given type can serve a channel-group + groupIndex edit.
     *  Handles the Pan/PanTilt and Tilt/PanTilt overlap. */
    static bool paletteTypeMatchesChannel(QLCPalette::PaletteType palType,
                                          int qlcChannelGroup, int groupIndex);

    /** Update @p pal's abstract value from @p rawValue for the given channel
     *  group + component index. Returns PaletteChanged / PaletteUnchanged /
     *  PaletteCantDerive (same semantics as updatePaletteForEdit).
     *
     *  @p ref is the fixture the edit came from. Pan/Tilt palettes store
     *  DEGREES (QLCPalette::valuesFromFixtures feeds them straight to
     *  Fixture::positionToValues), so the raw 0-255 slider value has to be
     *  scaled by that fixture's pan/tilt range. Pass nullptr only when no
     *  fixture is available; the range then falls back to 360/270 degrees. */
    PaletteEditOutcome updatePaletteForChannelType(QLCPalette *pal,
                                                   int qlcChannelGroup,
                                                   int groupIndex,
                                                   uchar rawValue,
                                                   const Fixture *ref = nullptr);

    /** Full-travel range in degrees of @p ref for a Pan or Tilt channel group,
     *  with sane defaults when the fixture or its physical data is missing. */
    static int positionMaxDegrees(int qlcChannelGroup, const Fixture *ref);

    /** Mark @p sceneId as edited (snapshot + dirty flag) and drop its
     *  runtime faders so the palette re-expands on the next tick. */
    void markSceneEdited(quint32 sceneId);

    /** Take the pre-edit snapshot of @p scene and flag it edited, once per
     *  Save/Revert round. No-op if it is already flagged. Every path that
     *  mutates a scene (or one of its palettes) on the programmer's behalf
     *  MUST go through here, or Revert restores from an empty snapshot. */
    void beginSceneEdit(Scene *scene);

    /** Put @p scene back the way @p snap found it. */
    void restoreSceneFromSnapshot(Scene *scene, const SceneSnapshot &snap);

};

#endif // PROGRAMMERCONTROLLER_H
