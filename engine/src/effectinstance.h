/*
  Q Light Controller Plus
  effectinstance.h

  One running instance of an effect script bound to a specific scene.
  Owns an EffectScript (its own QJSEngine), current input/param values,
  a persistent state object, and the last computed DMX write list.

  Threading model:
    runTick()   — must be called from the MAIN thread (QJSEngine constraint)
    dmxWrites() — may be called from the MasterTimer thread (mutex-protected)

  Licensed under the Apache License, Version 2.0 (the "License");
*/

#ifndef EFFECTINSTANCE_H
#define EFFECTINSTANCE_H

#include "spreadlayer.h"
#include <QMutex>
#include <QJSValue>
#include <QJSNumberCoercion>
#include <QVarLengthArray>
#include <QByteArray>

#include "beamocclusion.h"
#include <QColor>
#include <QHash>
#include <QSet>
#include <QList>
#include <QPair>
#include <QPointF>
#include <QElapsedTimer>
#include <QVariantMap>
#include <QVector3D>
#include <QVector>

#include "effectscript.h"
#include "palettefade.h"
#include "freerotation.h"
#include "stroberange.h"
#include "colourmix.h"
#include "headlayout.h"
#include <array>
#include "scenetransition.h"
#include "scenevalue.h"

#include "followspotframing.h"
#include "lightcatch.h"
#include "effectruns.h"
#include "flight.h"
#include "grouphead.h"
#include "showclock.h"
#include <memory>

class StageBeams;
class Doc;
class Scene;
class Fixture;
class QLCFixtureMode;
class QLCPalette;
class StageTarget;

class EffectInstance
{
public:
    struct DmxWrite {
        int     universeId;
        int     addr;        // universe-local address (0-511)
        uchar   value;
        quint32 fixtureId;   // for GenericFader FadeChannel creation
        quint32 channel;     // fixture-relative channel index
        bool    replace = false; // true → overwrite the scene value (bypass HTP)
                                 //        so the effect can drive a channel DOWN
        float   scale = -1.0f;   // >= 0: a dimmer on a head with no dimmer channel --
                                 //       this channel times @scale. @value is then
                                 //       @base * @scale, @base the look's own value;
                                 //       another effect's colour on the channel is
                                 //       scaled instead (EffectScriptRunner composes)
        uchar   base = 0;
        bool    multiply = false; // with @scale: what is UNDER the effect on this channel
                                  // (every layer and cue before it) times @scale, not
                                  // @base times it -- an intent's "level" on a head with
                                  // no dimmer (FadeChannel::Mix at depth 0)
        int     layer = 0;       // the effect's place in its look's list: lower wins
        bool    htp = false;     // a colour that only adds to what's there (a sparkle
                                 // over a pulse): combined highest-wins, not by layer
        float   depth = 1.0f;    // < 1: the effect fading in or out (depth()) -- written
                                 //      that far from what is under it to @value
                                 //      (FadeChannel::Mix); set by the runner
        bool    snap = false;    // a value that means nothing part way (a spin speed,
                                 // its stop): never mixed by depth, written whole
        bool    waiting = false; // a wave that has not reached its head yet
        bool    ended = false;   // ...or one that is done with it (the last wave out)
        int     heldWith = -1;   // a tail's: not the wave's own, but its look's colour or level
                                 // on that head, held while the wave written at this address
                                 // runs out (the look itself went with its cue)
        bool    showOnly = false; // on a Show-only fixture (set by the runner)
        int     gateSet = -1;    // the runner's gates of the scenes it plays for
        quint32 stamp = 0;       // Show only: the latest stamp of those that are the show
        int     steady = -1;     // >= 0: this value strobes the light, and this one stops it.
                                 //       Nothing resets a channel an effect lets go of (it keeps
                                 //       its last value), so the runner sends it as it lets go
        int     over = 0;        // > 0: it plays for an override hit, over that hit's own
                                 // values: the runner's place for it (overHit())
        bool    mixed = false;   // the script's own "mix": over what is under it, by
        bool    shared = false;  //      on the one dimmer of all its fixture's cells (SharedDimmer)
        float   mix = 1.0f;      //      this much (depth starts as this, and the
                                 //      effect's own fade takes its share of it)
    };

    EffectInstance(Doc *doc, quint32 sceneId, quint32 effectPaletteId);

    bool isValid() const { return m_script.isValid(); }
    /** Why it is not valid, in a few words: the look is gone, no effect is
     *  chosen, or the script's own lastError(). */
    QString error() const;
    /** What its script's tick() throws every frame (EffectScript::tickError()) */
    QString tickError() const { return m_script.tickError(); }

    quint32 sceneId()         const { return m_sceneId; }
    quint32 effectPaletteId() const { return m_effectPaletteId; }

    /** Where the moving lights' beams are, for an effect that reacts to them
     *  (EffectScript::wantsCaught()): its runner's, shared by all it runs.
     *  Without one (worked out off the stage) nothing is ever caught. */
    void setStageBeams(StageBeams *stage) { m_stage = stage; }
    /** It reacts to beams (see above). */
    bool wantsBeams() const { return m_script.wantsCaught() || m_script.flies(); }
    /** What it plays is a share of the lights' own level (Catch). */
    bool catches() const { return m_script.wantsCaught(); }
    /** It throws a ball of light (EffectScript::flies()): it starts at once,
     *  whatever its cue's fade in is. */
    bool flies() const { return m_script.flies(); }
    /** Where that ball was at the last tick, and the ends of its flight. */
    Flight::Place ballNow() const { return m_ball; }
    Flight::Ends flightEnds() const { return m_flightEnds; }
    /** The moving lights of @p stage in the scenes it plays, whatever kind
     *  of light the effect itself drives. */
    QList<quint32> sceneMovers(StageBeams &stage) const;

    /** Re-bind a PARKED persistent instance to the scene that is adopting it.
     *  Everything else — the QJSEngine, the script's own state, the phase it had
     *  reached — is deliberately left untouched: that continuity is the whole
     *  point of a persistent effect. Only the scene it draws its fixtures and
     *  base values from changes. */
    void rebindToScene(quint32 sceneId) { m_letGoAsTail = false; m_sceneId = sceneId; m_alsoScenes.removeAll(sceneId); }

    /** One look, one effect: another running scene that carries this effect
     *  palette (the same palette on two layers of a cue, or a cue-wide effect
     *  over several layers) is played by THIS instance too -- laid out with
     *  the first, each scene's fixtures written with its own base. Main
     *  thread. */
    void addScene(quint32 sceneId)
    { if (sceneId != m_sceneId && !m_alsoScenes.contains(sceneId)) m_alsoScenes.append(sceneId); }
    /** @p sceneId stopped: false when this instance doesn't play it. When it
     *  was the one it is bound to, the next scene it plays takes over (see
     *  hasOtherScenes()). */
    bool removeScene(quint32 sceneId);
    bool hasOtherScenes() const { return !m_alsoScenes.isEmpty(); }
    /** A scene carrying it (re)started -- a cue's GO, a hit's collection
     *  fired again, a chaser step: a run that ends (Once, N times, a
     *  one-shot) starts afresh, though another scene shares this engine;
     *  a loop runs on. Main thread. */
    void sceneStarted();
    /** It ends by itself (Once, N times, a one-shot) rather than looping. */
    bool endsByRuns() const;
    /** Started where its runs are over: a cue that only tracks it, come to
     *  by Back, by a jump or first of all. It opens on its last frame (Hold)
     *  or on nothing (Release) and never plays, until a cue sets it
     *  (sceneStarted()). Called before its first tick. Not for a loop, nor
     *  for a script that says itself when it is done (Fire Spread), whose
     *  last frame is only to be had by playing it: those play. */
    void startFinished();
    /** One cycle of a wave that loops (its script names a cycleParam), in
     *  ms; 0: it ends by itself, or has no cycle. */
    int loopCycleMs() const;
    /** ...and has: it holds its last frame. Main thread. */
    bool runDone() const { return m_oneShotDone; }
    /** It plays for hits only, and a hit lets go once its runs are over
     *  (PadRun::letGoFinishedOneShots()): Release keeps the last frame until
     *  then. Letting go here showed the hit's own look, at full, for the
     *  moment the hit took to stop. Main thread. */
    void setEndsItsHit(bool ends) { m_endsItsHit = ends; }
    /** The override hit it plays for: the runner's place for it, 0 for none
     *  (EffectScriptRunner::placeOverHits()). Main thread. */
    int overHit() const { return m_overHit; }
    void setOverHit(int place) { m_overHit = place; }

    // --- An early GO (main thread; EffectScriptRunner) ------------------------
    // A wave set to finish (QLCPalette::earlyGo()) outlives the scene that
    // carried it: the scene is "leaving", and the waves already on their way
    // run out to the last head, no new one behind them.
    /** Let go of as a tail (destroyInstancesForScene()): its look went with
     *  its cue, so it goes from where it is to what is there, not by way of
     *  the look's own level. */
    void setLetGoAsTail(bool on) { m_letGoAsTail = on; }
    bool letGoAsTail() const { return m_letGoAsTail; }
    /** Such a wave: its script names its cycle, and it is set to finish. */
    bool finishesEarlyGo() const;
    /** ...still running, and far enough in that starting over would show. */
    bool hasTail() const;
    const QString &scriptPath() const { return m_scriptPath; }
    /** @p sceneId stopped or was started again by a newer engine: its heads
     *  play on here. @p sure: a newer wave takes over from it. */
    void setLeaving(quint32 sceneId, bool sure);
    void clearLeaving(quint32 sceneId) { m_leaving.remove(sceneId); }
    bool isLeaving(quint32 sceneId) const { return m_leaving.contains(sceneId); }
    /** Leaving scenes: when each left (nowMs()), -1 once sure. */
    const QHash<quint32, qint64> &leaving() const { return m_leaving; }
    /** Nothing but a tail: every scene it plays is leaving. */
    bool isTail() const { return !m_leaving.isEmpty() && m_leaving.size() >= 1 + m_alsoScenes.size(); }
    /** Plays @p sceneId, and it is not leaving. */
    bool playsLive(quint32 sceneId) const { return sceneIds().contains(sceneId) && !m_leaving.contains(sceneId); }
    qint64 runMs() const { return nowMs(); }
    /** Take over the depth of @p other, a wave it starts over the tail of. */
    void takeDepthFrom(const EffectInstance *other);
    /** The last frame, less the heads of scenes it no longer plays. */
    void pruneResults();

    /** Every scene it plays: the one it is bound to first. */
    QList<quint32> sceneIds() const { return QList<quint32>() << m_sceneId << m_alsoScenes; }
    /** The scenes the last tick played: their fixtures have had a frame of
     *  this effect (a scene just added has not, until the next tick). */
    const QList<quint32> &tickedScenes() const { return m_tickedScenes; }

    // --- Release fade-out (main thread) ---------------------------------------
    // When a look stops, instead of snapping off the effect can keep rendering
    // with a linearly decaying envelope for @p ms, then be removed. Dormant
    // unless the look sets a Fade Out time. With a depth fade (fadeDepthIn())
    // it is the depth that goes, from where it is, over @p ms.
    void startFadeOut(uint ms);
    /** A release that goes both ways (a later cue removed or replaced it,
     *  its fades following the cue's): the channels in @p upKeys (upKey())
     *  -- where letting the effect go raises the level -- go over @p upMs,
     *  the rest over @p downMs, each from where it is. Depth fades only. */
    void startFadeOut(uint downMs, uint upMs, const QSet<quint64> &upKeys);
    void cancelFadeOut()       { m_letGoAsTail = false; m_fadingOut = false; m_splitRelease = false; }
    /** After startFadeOut(): these channels (upKey()) let go each on a time,
     *  wait and curve of its own -- the pan and tilt of a head the next cue
     *  points, on that position's fade in. */
    void letGoOn(const QHash<quint64, PaletteFade> &fades);
    /** The key of a fixture's channel in startFadeOut()'s @p upKeys. */
    static quint64 upKey(quint32 fixtureId, quint32 channel)
        { return (quint64(fixtureId) << 32) | channel; }
    /** In a release that goes both ways (startFadeOut() with up keys). */
    bool splitRelease() const { return m_splitRelease; }
    /** The depth of a fixture's channel: depth(), or in a release that goes
     *  both ways, the up ramp's for a channel that goes up. */
    float depthFor(quint32 fixtureId, quint32 channel) const;
    /** depthFor() of a write that is a share of the light's level (Catch's,
     *  DmxWrite::multiply). The level fades by itself, so the share is not
     *  part way on top of it -- part way it let the level through, and the
     *  lights with no beam on them glowed as their cue came and went. As it
     *  starts, from what each light showed (setBefore()): a dark one at
     *  once, one that was up eased down from there. As it goes, a light
     *  whose level goes with it keeps its share; one that stays up is eased
     *  back to its level. */
    float depthOfShare(const DmxWrite &w) const;
    /** What each light was sent just before this started, by channel
     *  (StageBeams::before()). */
    void setBefore(const QHash<quint32, QByteArray> &values) { m_before = values; }
    bool isFadingOut() const   { return m_fadingOut; }
    bool fadeOutDone() const;

    // --- Depth (main thread): an effect's fade in / out ----------------------
    // (Scene::setPaletteFade on an effect; the Show Tree's effect fades.) Its
    // depth -- how far its writes go from what is under them to its own
    // values (DmxWrite::depth, FadeChannel::Mix) -- comes up over its fade
    // in and goes over its fade out, while the look under it fades on its
    // own time. Allocation-free: a ramp of a few numbers.
    /** Depth from 0 (@p fromZero: a fresh start) or from where it is now
     *  (the look came back while it was going) up to 1 over @p ms, @p
     *  alreadyMs of which have passed (its scene started that long ago).
     *  From then on its release fade lowers the depth, not the envelope.
     *  @p waitMs: it stays where it is that long first (its look's delay,
     *  Scene::PaletteFade); a run that ends starts when the wait is over. */
    void fadeDepthIn(uint ms, qint64 alreadyMs, bool fromZero, uint waitMs = 0);
    /** The curve its depth follows, in and out (FadeShape::Shape). */
    void setDepthShape(int shape) { m_depthShape = shape; }
    int depthShape() const { return m_depthShape; }
    /** Its depth now, 0..1: 1 without a depth fade. */
    float depth() const;
    /** On a depth fade (fadeDepthIn() was called). */
    bool hasDepthFade() const { return m_depthFade; }
    /** Its depth is still on its way in or out. */
    bool depthMoving() const
        { return m_depthFade && (depth() != m_depthTo || (m_splitRelease && upDepth() != m_depthTo)
                                 || (m_splitRelease && depthClockMs() - m_depthStartMs < qint64(m_letGoMs))); }
    /** The depth fade's clock, ms (tests: pinned with setDepthClock()). */
    qint64 depthClockMs() const { return m_depthTestMs >= 0 ? m_depthTestMs : m_depthClock.elapsed(); }
    /** Pin the depth fade's clock at @p ms (tests); -1: its own again. */
    void setDepthClock(qint64 ms) { m_depthTestMs = ms; }

    // --- Input values (main thread, set by EffectScriptRunner on input events) ---
    void setInputValue(const QString &slotName, float norm01);
    float inputValue(const QString &slotName) const;

    // --- Named data channels (joystick, beat, …) injected before each tick ---
    void setDataChannels(const QHash<QString, QVariantMap> &channels);

    /** Last followspot beam position (pan/tilt degrees) per fixture, supplied by
     *  the runner before each tick.  Exposed to the script as fixture.lastSpot so
     *  followMode = "lastPosition" can seed its setpoint and avoid jumping when a
     *  new scene's followspot takes over. */
    void setLastSpotPositions(const QHash<quint32, QPointF> &deg) { m_lastSpotIn = deg; }

    /** Per-fixture pan/tilt (degrees) the last runTick() produced.  The runner
     *  accumulates these into its persistent last-spot store. */
    QHash<quint32, QPointF> lastIntentDegrees() const { return m_lastIntentDeg; }

    /** Names of data channels this script subscribes to. */
    QStringList dataChannelKeys() const { return m_script.dataChannelKeys(); }

    // --- Param values ---
    void setParamValue(const QString &name, double value);
    void setStringParamValue(const QString &name, const QString &value);

    /** Re-read this look's param values from its palette onto the LIVE instance
     *  (main thread), without resetting JS state. Called when the user edits a
     *  param so the change reaches the running effect on the next tick. */
    void reloadParamsFromPalette(bool restart = true);

    // --- Live overrides (a VC control; docs/design/VC_EFFECT_CONTROLS.md) ---
    /** The host Spread amount (cycles) and colour 1's hue (0..1), as
     *  override names beside the script's own params. */
    static QString spreadOverrideKey() { return QStringLiteral("__spreadAmount"); }
    static QString hueOverrideKey() { return QStringLiteral("__hue1"); }
    /** Play @p name at @p value while this instance runs, over its palette's:
     *  a script param, spreadOverrideKey() or hueOverrideKey(). Kept across
     *  reloadParamsFromPalette(). Main thread. */
    void setOverride(const QString &name, double value);
    /** Back to the palette's value (the script's default when it pins none). */
    void clearOverride(const QString &name);
    void clearOverrides();
    const QHash<QString, double> &overrides() const { return m_overrides; }

    /** The follow spot's beam as the pad has it for this run (D-pad Left /
     *  Right), kept apart from the look's parameters and the overrides (a
     *  VC control's store never takes it): gone when the effect stops. */
    void setFollowSpotPad(const FollowSpotFraming::Pad &pad) { m_followPad = pad; }
    FollowSpotFraming::Pad followSpotPad() const { return m_followPad; }
    /** Its look's size as it plays (live controls in it), as of now. */
    FollowSpotFraming::Look followSpotLook() const { return FollowSpotFraming::fromParams(m_paramValues); }
    bool isFollowSpot() const { return m_isFollowSpot; }
    /** The fade a beam-size re-aim asks for (ms): next to none for a head
     *  that is still -- it goes straight to the aim for the new beam -- while
     *  one that is moving keeps going as it was (Scene::requestReaim(..,
     *  true)). */
    static constexpr uint kFollowBeamReaimMs = 1;
    /** What @p name plays at now (override, palette or default); @p ok false
     *  when the script has no such param. Host keys: their current value. */
    double paramValue(const QString &name, bool *ok = nullptr) const;
    QList<EffectScript::ParamDef> paramDefs() const { return m_script.paramDefs(); }

    // --- Run one tick (MAIN THREAD ONLY) ---
    void runTick();

    /** Off the stage (the Blind view, BlindEffects): its time is @p ms,
     *  set before each runTick(), not its own clock, and it plays as if
     *  its scene were up, running or not. -1 (the default): the stage. */
    void setOffStageClock(qint64 ms) { m_offStageMs = ms; }

    /** How many times its heads' places on the floor (targetDistance,
     *  floorPlace) were worked out: once a layout, not once a tick
     *  (hotpath_test). */
    quint64 placesWorkedOut() const { return m_placesWorkedOut; }

    // --- Read last results (any thread, mutex-protected) ---
    QList<DmxWrite> dmxWrites() const;

    /** True if the last tick drove nothing (all writes 0 / none) — e.g. a note
     *  effect with no held notes and no live animation. */
    bool lastFrameEmpty() const { return m_lastFrameEmpty; }

    /** True if the script reacts to an input data channel (midi/audio/joystick):
     *  such an effect can safely idle when its frame is empty and wake on input.
     *  A purely time-driven effect (no data channels) returns false and always
     *  ticks. Nor does a follow spot that brings up the floor lights: those
     *  follow the subject, which moves with no input of the runner's (the
     *  pad's glide, a drag on the plot), and a Nearest frame is all zeros
     *  but one cell -- it froze there (bench 0.7.0, NF4/NF5). */
    bool canIdle() const;

    /** Tick on the next frame even if the last one drove nothing: a setting
     *  changed (reloadParamsFromPalette(), setOverride()). */
    void wake();

    /** Drop the last tick's writes so writeDMX() stops asserting them. Any
        runTick() bail-out must call this, or the effect's final frame stays
        pinned on the output at Override priority. */
    void clearResults();

    /** Force a V4 garbage-collection pass on this instance's QJSEngine. runTick()
        allocates a fresh fixtures array + per-fixture objects every tick, which
        QJSEngine only reclaims lazily — under continuous ticking the heap grows
        unbounded. The runner calls this periodically to bound RSS. */
    void collectGarbage();

    // Returns the scene's fixture list filtered by the script's declared fixtureTypes.
    // If the script declares no types, all scene fixtures are returned.
    QList<quint32> effectiveFixtureIds() const;
    /** The fixture kinds the script is for (effect.fixtureTypes). */
    QStringList scriptFixtureTypes() const;

    /** One drawable CELL per fixture HEAD, with its grid position. A multi-head /
     *  pixel fixture yields one cell per head (so effects can address individual
     *  pixels — RGB Matrix parity), a single-head fixture yields one cell. */
    struct EffectCell {
        quint32 fixtureId;
        int     head;
        int     col;
        int     row;
        bool operator==(const EffectCell &o) const
        {
            return fixtureId == o.fixtureId && head == o.head && col == o.col && row == o.row;
        }
    };
    /** Build the per-head cell list + grid size the effect draws on. Sourced from
     *  the scene's fixture-group head layouts (concatenated left→right), filtered
     *  by the script's fixtureTypes; falls back to a 1-D strip of every head of
     *  the loose fixtures when no group layout applies. */
    QList<EffectCell> effectiveCells(int &gridCols, int &gridRows) const;

    /** A head as the spread preview draws it: where it stands (metres, on
     *  the floor plan; its head-layout cell when nothing is placed) and its
     *  phase in cycles. */
    struct SpreadDot
    {
        QPointF plan;
        int col = 0, row = 0;
        double phase = 0;
    };
    /** Each head's spread, as the effect would get it now (the look
     *  editor's preview). @p centre / @p hasCentre: the target it spreads
     *  from, for the target axes. */
    QList<SpreadDot> spreadPreview(QPointF *centre = nullptr, bool *hasCentre = nullptr) const;
    /** The look's Aim target, the centre for spreading out from or round
     *  it. False when the look has none. */
    bool aimCentre(QVector3D *centre) const;

    /** Host scene's actuation level [0..1]: ramps 0→1 over the scene's fade-in,
     *  then holds at 1. Applied to the effect's intensity/colour output so the
     *  effect fires in sync with the scene rather than independent of it. */
    float sceneEnvelope() const;

    /** The look's master Dimmer, and the base values marked to be worked out
     *  when something first reads them. Once per runTick(), and cheap: an
     *  effect that only sets colours (replace writes) never reads a base
     *  value, and over a pixel rig working them out anyway was milliseconds
     *  a tick. */
    void prepareSceneBase();
    /** Rebuild m_sceneBaseValues: the DMX value the scene's *non-effect* looks
     *  (Colour/Dimmer palettes + baked values) assign to each fixture channel.
     *  Lets an intensity effect flicker *around* the scene's base rather than
     *  replacing it with an absolute value. Called by ensureSceneBaseValues()
     *  on the first read of a tick; public so a test can time it. */
    void buildSceneBaseValues() const;
    void addSceneBaseValues(Scene *scene) const;
    /** addSceneBaseValues()' own part: @p scene's looks as it paints them. */
    void collectSceneBase(Scene *scene, QHash<quint64, uchar> &mine) const;
    /** The scene lighting @p fid with a look of @p type (a
     *  QLCPalette::PaletteType) where @p scene's looks leave it out
     *  (Scene::addBaseScene), running now; null: none. */
    Scene *baseSceneFor(const Scene *scene, quint32 fid, int type) const;
    /** ...which this does, once a tick. Only inside a tick: the base values
     *  belong to one (prepareSceneBase() arms it), so parseIntents() or
     *  buildFixturesArray() called on their own -- as tests do -- see what
     *  they always have, which is nothing. */
    void ensureSceneBaseValues() const
    { if (m_sceneBaseArmed && !m_sceneBaseBuilt) buildSceneBaseValues(); }

    /** Scene base DMX value for (fixtureId, channel), or @p dflt if the scene's
     *  looks don't drive that channel. */
    uchar sceneBaseValue(quint32 fid, quint32 channel, uchar dflt) const;
    /** True when the scene's looks drive (fixtureId, channel) at all; false
     *  for QLCChannel::invalid() without working the base values out. */
    bool hasSceneBaseValue(quint32 fid, quint32 channel) const;

    /** A WLED look (QLCPalette::wledEffect()): what WLED fixtures in it are
     *  sent -- the effect, its controls and the look's colours, on their own
     *  channels. They run it; the script never sees them. Public for the
     *  move-in-black peek (WledLookCache): what a cue will send them. */
    QList<DmxWrite> wledDeviceWrites() const;

private:
    /** A tail of a loop (isTail()): the waves on their way run out, each
     *  head to the end of the last one, no new wave behind them. Sets the
     *  cells' phases (or _time, with no spread of the host's) and
     *  m_cycleDone. False: not one. */
    bool playLoopOut(QJSValue &inputs);
    QJSValue buildFixturesArray(const QList<EffectCell> &cells, int gridCols, int gridRows);
    struct FixtureFacts;
    void readFixtureFacts(const Fixture *fxi, FixtureFacts &f) const;
    /** Where a cell stands: its own place for a pixel fixture's head (asked
     *  once a fixture, kept in @p headsAt), its middle for a one-head light. */
    QVector3D headPlace(const EffectCell &cell, const FixtureFacts &f,
                        QHash<quint32, QVector<QVector3D>> &headsAt) const;
    /** effect.startPoint: "_startFrom", "_startOrder" and "_startFar",
     *  worked out again when the start or the heads' places changed. */
    void measureFromStart(const QList<EffectCell> &cells, bool placesChanged);
    /* Both fill @p obj, making it the first time: a member's aim object is
       kept and changed in place, so the cells that hold it are told once
       and not again (naming a property on 6,144 cells a tick was most of
       what handing the rig over cost). */
    /** @p head: an arm of a multi-arm fixture (AimSolver::arms()), aimed
     *  from its own origin; -1, the fixture as one. */
    void aimAtObject(QJSValue &obj, quint32 fid, const QVector3D &pos, QLCPalette *effectPal,
                     const BeamOcclusion::Model &sight, int head = -1);
    /** @p framed: the aim geometry is on @p obj now -- so that it can be
     *  taken off again if the head loses it. */
    void sceneTargetObject(QJSValue &obj, bool &framed, quint32 fid, StageTarget *st,
                           const BeamOcclusion::Model &sight, int head = -1);
    /** Line of sight onto a script's aim object: blocked, blockedBy,
     *  blockedKind, blockedAt, clearance (see docs/dev/EFFECTSCRIPT_API.md). */
    void setSight(QJSValue &obj, const BeamOcclusion::Hit &hit) const;
    QJSValue buildInputsObject() const;
    /** What it runs on (a SpeedMasters::Assignment): its own "__speedMaster"
     *  param, else its look's effective speed master. */
    int speedAssignment() const;
    QJSValue buildPalettesObject() const;
    /** The look's colours, in its order (those after this effect, else all),
     *  and its master dimmer (1 when it has none) -- what the effect's colour
     *  slots and palettes.look are filled from. */
    /** The Colour/Dimmer palettes under this effect (its own); @p dimmer
     *  -1 when it has none. */
    void ownLook(QList<QColor> &colours, double &dimmer) const;
    /** ownLook() of one that takes them all (QLCPalette::effectOwnsLook());
     *  @p dimmer -1: none. */
    static void ballLook(const Doc *doc, const QList<quint32> &pals, quint32 effectPaletteId,
                         QList<QLCPalette *> &colours, double &dimmer);
    void lookColours(QList<QColor> &colours, double &dimmer, bool *haveDimmer = nullptr) const;
    /** sceneLookColours() as the palettes themselves. */
    static void sceneLookPalettes(Doc *doc, quint32 sceneId, quint32 effectPaletteId,
                                  QList<QLCPalette *> &colours, double &dimmer, bool *haveDimmer = nullptr);
    /** Give each head its "look" (EffectScript::playsPalettes()): the look's
     *  colours, in palettes.look.colors' order, as that head shows them.
     *  Worked out again when the heads (@p rebuild) or the palettes change. */
    void handLookPerHead(const QList<EffectCell> &cells, bool rebuild);
public:
    /** The look's colours (and dimmer) the effect @p effectPaletteId in scene
     *  @p sceneId sees: its own, else the look's static ones. What an
     *  instance reads, and what the Look Editor's palette strips draw, from
     *  this one rule (no live overrides). */
    static void sceneLookColours(Doc *doc, quint32 sceneId, quint32 effectPaletteId,
                                 QList<QColor> &colours, double &dimmer, bool *haveDimmer = nullptr);
    /** Where an answer's key @p name is read from (0 .. intentKeyCount() - 1),
     *  or -1 for a key the host ignores. */
    static int intentKeyPlace(QStringView name);
    static int intentKeyCount();

    /** A laser's pattern channel in @p mode (into @p channel) and the DMX
     *  value of each pattern it can be set to, in order: the "pattern"
     *  intent's index picks one. Empty: no pattern channel. */
    static QList<uchar> patternSlots(const QLCFixtureMode *mode, quint32 &channel);
    /** The fixtures and groups the look is on, before any type filter:
     *  what this scene writes (less any it leaves out for this effect). */
    QList<quint32> lookFixtureIds() const;
private:
    /** What the effect lays out over: lookFixtureIds(), or ONE effect's
     *  fixtures across several scenes (Scene::layoutSpan()). */
    QList<quint32> layoutFixtureIds() const;
    /** @p fxIds less WLED fixtures that run it themselves, filtered by the
     *  script's fixtureTypes. */
    QList<quint32> typeFiltered(QList<quint32> fxIds) const;
    /** Their run has ended (Once, N times): @p release lets go of them,
     *  else they hold their last settings -- and a WLED on its own API
     *  freezes on its frame (WledFixture::kFreezeOption). */
    void endDeviceRun(QList<DmxWrite> &device, bool release) const;
    QJSValue buildParamsObject() const;
    QJSValue buildDataChannelsObject() const;

    /** One key of a head's answer, as its number: what every reader of an
     *  answer asks of it (set or not, its number, its whole number as JS
     *  would make it). */
    struct IntentValue
    {
        double v = 0.0;
        bool set = false;
        bool isUndefined() const { return !set; }
        double toNumber() const { return v; }
        int toInt() const { return QJSNumberCoercion::toInteger(v); }
    };
    /** The effect's own Colour and Dimmer looks, put on every answer that
     *  gives none of its own (ownLook()); dimmer -1 when it has none. */
    struct OwnLook
    {
        QList<QColor> colours;
        double dimmer = -1.0;
    };
    /** A script's answers as numbers (EFFECTSCRIPT_API.md "Answers as
     *  numbers"): { keys: [...], values: Float64Array } -- a row a head, a
     *  column a key, NaN for a key a head does not give. valid when
     *  @p answer is one; values points into bytes, kept here. */
    struct PackedAnswers
    {
        bool valid = false;
        QVarLengthArray<int, 8> places;     //!< each column's IntentKey place, -1 ignored
        int rows = 0;
        const double *values = nullptr;
        QByteArray bytes;
        QVector<double> aligned;            //!< bytes copied, when not aligned for a double
    };
    PackedAnswers packedAnswers(const QJSValue &answer) const;
    /** Whether the script may answer as numbers (on; a test turns it off
     *  to hold both forms of answer to the same DMX). */
    bool m_numberAnswers = true;
    friend class LightCatch_Test;
    friend class Throw_Test;
    static bool isPackedAnswer(const QJSValue &answer);

    QList<DmxWrite> parseIntents(const QJSValue &intents,
                                 const QList<EffectCell> &cells,
                                 const OwnLook *own = nullptr) const;

    /* What the script is handed is kept from tick to tick: building a JS
       object for every head of every fixture, every tick, was most of what
       an effect on a big rig cost -- the script itself next to nothing. A
       fixture's facts (its name, heads, what it can do) are read again only
       when it changes, its place on the rig each tick but once a fixture,
       not once a head; the cells are rebuilt when the cells or a fixture
       change. A fresh array holds them each tick, so a script that sorts
       the list it is given does not sort the next one. */
    struct FixtureFacts
    {
        Fixture *fixture = nullptr;
        const void *mode = nullptr;     //!< its mode, to see it change
        QString name;
        int heads = 0;
        float panRange = 360.0f, tiltRange = 270.0f;
        float lensMin = 0.0f, lensMax = 0.0f;
        bool hasPanTilt = false, hasRGB = false, hasColorWheel = false;
        bool hasDimmer = false, hasGobo = false, hasShutter = false, hasZoom = false;
        /** It only switches on and off: a relay (the Switch output rule)
         *  or a silk flame (its fan's relay). Its level is all or none. */
        bool switches = false;
        QVector<StrobeRange> strobes;   //!< its own strobe, channel by channel; empty: none
        bool laser = false;             //!< FixtureRest::drivesAsLaser()
        uint rules = 0;                 //!< its Fixture::OutputRules, to see them change
        QVector3D pos;
        QJSValue posObj;                //!< shared by its cells
        quint64 seen = 0;               //!< the tick it was last looked at
        bool aimAtSet = false;          //!< its aim object is on its cells now
        bool sceneTargetSet = false;    //!< ...and its scene target
        bool lastSpotSet = false;       //!< ...and where its beam was left
        bool lookAimSet = false;        //!< ...and where the look points it
        bool lookAimWanted = false;     //!< the look points it at all, this tick
        /** Where its beam was left and where the look points it, as the
         *  script sees them: made once, changed in place. */
        QJSValue lastSpotObj, lookAimObj;
        QVector<int> arms;              //!< AimSolver::arms(): each aimed on its own
        /** The one dimmer over heads that each have a colour (a bar of
         *  pixels, two arms): QLCChannel::invalid() when there is none. */
        quint32 sharedDimmer = QLCChannel::invalid();
        /** This head's own channels, with the whole fixture's for a head
         *  that has none: read off the mode when the fixture changes, not
         *  once a head a tick (a QLCFixtureHead copy is six containers). */
        QVector<QList<quint32>> headChannels;
        /** Free rotation (FreeRotation), per head: [head][Pan/Tilt]. Empty
         *  when no head of it spins. */
        QVector<std::array<FreeRotation::Spin, 2>> spin;
    };
    QHash<quint32, FixtureFacts> m_facts;
    /** The aim objects one MEMBER is handed -- a fixture (head -1), or one
     *  arm of a multi-arm one: (fixture << 32) | (head + 1). Kept and
     *  changed in place, like the facts. */
    struct MemberAim
    {
        QJSValue aimAt;                 //!< the script's bound targets
        QJSValue sceneTarget;           //!< the scene's own Aim look
        bool framed = false;            //!< sceneTarget carries the aim geometry
        quint64 seen = 0;               //!< the tick it was last filled
    };
    QHash<quint64, MemberAim> m_memberAims;
    QVector<QJSValue> m_cellObjects;
    /** The palettes the cells' "look" was worked out for (handLookPerHead()). */
    QStringList m_lookPerHead;
    /** The cells' array, kept: what the script is handed each tick is a COPY
     *  of it (Array.prototype.slice -- a block copy inside the engine), so
     *  one that sorts the list it is given still does not sort the next
     *  one, without naming 6,144 array places from C++ every tick. */
    QJSValue m_cellArray, m_sliceFn;
    QList<EffectCell> m_cellsBuilt;
    int m_cellsBuiltCols = -1, m_cellsBuiltRows = -1;
    quint64 m_factsTick = 0;

    /* Which fixtures the script's fixtureTypes let through, by fixture and
       the mode it had: the answer walks every channel of every fixture, and
       effectiveCells() asks once a tick. */
    mutable QHash<quint32, QPair<const void *, bool>> m_typeMatch;
    /** What the Strobe effect makes of a fixture, for its mode: 2 a light, 1 a laser with a strobe of its own, 0 neither. */
    mutable QHash<quint32, QPair<const void *, int>> m_strobeKind;
    /* Which fixtures could be floor lights (FloorFollow::cannotPoint()),
       by fixture and mode, for the type "floor": the same walk of every
       channel, kept the same way. Where it stands is asked each time. */
    mutable QHash<quint32, QPair<const void *, bool>> m_floorCandidate;
    /** Which can catch a beam (LightCatch::catches()), for the type "fixed",
     *  kept the same way with what the show says the light is. */
    mutable QHash<quint32, QPair<const void *, bool>> m_canCatch;
    mutable QStringList m_typesLower;       //!< fixtureTypes(), lowered once
    mutable bool m_typesLowerBuilt = false;
    /* A colour wheel's slots (ColourMix::wheels()), by fixture and the mode
       it had: an RGB colour on a head with no RGB picks its slot every
       frame, and reading the capabilities' colours each time was the cost. */
    mutable QHash<quint32, QPair<const void *, QVector<ColourMix::Wheel>>> m_wheelSlots;
    /* The loose fixtures' head layouts (effectiveCells()' last resort):
       resolving one builds its library key and a cell for every head, so
       they are kept while the fixtures, their modes and the show's head
       layouts are the ones they were worked out for. */
    mutable QList<quint32> m_looseKey;
    mutable QVector<const void *> m_looseModes;
    mutable QList<HeadLayout> m_looseLayouts;
    mutable bool m_looseAnyGrid = false;
    mutable quint32 m_looseLayoutGen = 0;
    /** ...and the cells they make: a pure function of those fixtures, their
     *  modes and those layouts, so the 6,144 of a step rig are laid out
     *  once, not 50 times a second. */
    mutable QList<EffectCell> m_looseCells;
    mutable int m_looseCols = 1, m_looseRows = 1;

    Doc    *m_doc;
    quint32 m_sceneId;
    QList<quint32> m_alsoScenes;    //!< addScene(): the other scenes it plays
    QHash<quint32, qint64> m_leaving;   //!< setLeaving()
    QString m_scriptPath;
    bool m_letGoAsTail = false;     //!< setLetGoAsTail()
    /** The answer's "mix": its writes from @p from on, only that far over
     *  what is under them; letGoOfMixed(): those it had to scale instead,
     *  put out once it is done with them. */
    void mixOver(QList<DmxWrite> &writes, int from, float mix, Fixture *fxi,
                 const QList<quint32> &headChannels, quint32 sharedDimmer) const;
    void letGoOfMixed(QList<DmxWrite> &writes) const;
    /** A tail's look on the heads its wave plays: @p writes gains what the
     *  look set there and the wave does not (DmxWrite::heldWith). */
    void holdLookUnderTail(QList<DmxWrite> &writes) const;
    /* The last wave out, while it is only a tail (isTail()). */
    int m_tailRuns = 0;             //!< N times: the cycles each head plays, the rest dropped; 0: not a tail
    double m_tailCycle = -1.0;      //!< a loop: the cycle count each head stops at; < 0: not a tail
    mutable double m_tickTime = 0.0;    //!< this tick's _time
    enum CellStage : char { CellPlaying = 0, CellWaiting, CellEnded };
    QVector<char> m_cellStage;      //!< each cell's, when heads start or end one by one; else empty
    quint32 m_effectPaletteId;

    EffectScript     m_script;
    QJSValue         m_state;
    ShowClock        m_elapsed;
    qint64           m_offStageMs = -1;     //!< setOffStageClock()
    bool             m_startsFinished = false;  //!< startFinished()
    qint64           m_aheadMs = 0;         //!< ...: how far its clock was put on, to the end of its runs
    /** Its time, ms: m_elapsed, or the off-stage clock. */
    qint64 nowMs() const { return m_aheadMs + (m_offStageMs >= 0 ? m_offStageMs : m_elapsed.elapsed()); }
    /** The clock it reads and the whole beat _beatCount counts from --
     *  set on the first tick, and again when its speed master changes. */
    mutable int      m_clockAssignment = -2;
    SpreadLayer::Settings m_spreadBuilt;    //!< what the cells' "phase" was worked out for
    QVector3D        m_spreadCentre;        //!< ...and round which target
    bool             m_spreadHadCentre = false;
    /** EffectScript::wantsTargetDistance(): the cells' "fromTarget" was
     *  worked out round this centre (aimed or centre stage); the farthest. */
    bool             m_distBuilt = false;
    bool             m_distAimed = false;
    QVector3D        m_distCentre;
    double           m_distFar = 0.0;
    /** EffectScript::wantsFloorPlace(): the heads' extent on the floor,
     *  {x0, y0, x1, y1} (metres), handed in as "_floorBox". */
    QJSValue         m_floorBox;
    quint64          m_placesWorkedOut = 0;
    /** EffectScript::mirrorPairsParam() was on: the cells hold "mirrorOf". */
    bool             m_mirrorBuilt = false;
    /** EffectScript::wantsFloorFollow(): the floor cells (indexes into the
     *  cells) and where each stands on the floor (metres), found again when
     *  the cells or where they stand change; their "floorLevel" was worked
     *  out for this subject and these settings. */
    QVector<int>     m_floorCells;
    QVector<QPointF> m_floorPoints;
    bool             m_floorBuilt = false;
    bool             m_floorAimed = false;
    QVector3D        m_floorSubject;
    int              m_floorMode = -1;
    double           m_floorRadius = -1.0;
    /** EffectScript::wantsCaught(): the runner's beams, what the cells catch
     *  of them, and when it was last asked (nowMs(); -1: not yet). */
    void addCaught(QJSValue &inputs, const QList<EffectCell> &cells);
    /** EffectScript::flies(): "_light" (where the ball is), "_caught" (how
     *  much of each cell is on it) and "_dt". Who throws it is read until it
     *  leaves, where it lands all the way. */
    void addFlight(QJSValue &inputs, const QList<EffectCell> &cells);
    Flight::Settings flightSettings() const;
    Flight::Ends     m_flightEnds;
    Flight::Place    m_ball;
    int              m_flightRun = -1;      //!< the run whose ball has left; -1: none yet
    /** Pan and tilt (fixture degrees) @p member points at the ball with, now
     *  at @p world: on from where it pointed last, never a turn round
     *  because the bearing passed a seam (AimSolver::solveAlong()). */
    bool followBall(const GroupHead &member, const QVector3D &world, float &panDeg, float &tiltDeg) const;
    mutable QHash<GroupHead, QPointF> m_following;
    int              m_followingRun = -1;   //!< the run they follow
    /** "_dt": the seconds since the last tick. */
    void addTickLength(QJSValue &inputs);
    void setCatchCells(const QList<EffectCell> &cells);
    /** "_caught": @p caught as numbers, four a head (null: all 0). */
    void handCaught(QJSValue &inputs, const QVector<LightCatch::Caught> *caught, int cells) const;
    /** mixOver() for a script that flies, which has the stage's levels to
     *  read: a head's writes, from @p first of @p writes on, made @p share
     *  of the way from what is under them, its colour by how bright the
     *  light under it is. A cell of many on @p sharedDimmer is worked out
     *  with the others, as in mixOver() (SharedDimmer). @p level: the
     *  answer's own dimmer (0..1). */
    void layOver(QList<DmxWrite> &writes, int first, Fixture *fxi, int head, const QList<quint32> &channels,
                 quint32 sharedDimmer, float share, float level) const;
    /** What a light the ball touches had before it did. */
    struct Under
    {
        float level = 0.0f;         ///< how far up its dimmer was (0..1), read off the output
        quint64 tick = 0;           ///< the last tick (m_factsTick) it was touched
    };
    float underLevel(const Fixture *fxi, quint32 dimmer) const;
    mutable QHash<quint32, Under> m_under;
    StageBeams      *m_stage = nullptr;
    QVector3D        m_startAt;             //!< where it starts from now (measureFromStart())
    bool             m_startAimed = false, m_startBuilt = false;
    QVector<QPointF> m_startPlaces;         //!< where each cell stands on the floor (metres)
    QVector<qint32>  m_startHeads;          //!< the cells there are
    double           m_startFar = 0.0;
    QJSValue         m_startFrom, m_startOrder;
    mutable QHash<quint64, QPair<DmxWrite, int>> m_mixedLast;   //!< mixOver()'s scaled ones, and the ticks since
    std::unique_ptr<LightCatch> m_catch;
    qint64           m_caughtMs = -1;
    mutable double   m_startBeat = 0;
    /** Own speed: the effect's time, run at its "__ownRate" (×1 = as
     *  made). Summed tick by tick so a rate change never jumps the
     *  effect's phase; at ×1 it is m_elapsed exactly. */
    mutable double   m_ownMs = 0;
    mutable qint64   m_ownLastMs = 0;

    /** The stage-laid grid of a multi-group look (effectiveCells()): placing
     *  every head on the stage is milliseconds a tick, so it is kept for up to
     *  a second, or until the look's groups or fixtures change. */
    mutable QList<EffectCell> m_stageCells;
    mutable int               m_stageCols = 0, m_stageRows = 0;
    mutable QList<quint32>    m_stageKey;
    mutable QElapsedTimer     m_stageAge;

    QHash<QString, float>      m_inputValues;
    QHash<QString, double>     m_paramValues;
    QHash<QString, double>     m_overrides;     //!< setOverride(): over the palette's
    /** The palette's spread with the override's amount over it. */
    SpreadLayer::Settings spreadSettings(const QLCPalette *pal) const;
    QHash<QString, QString>    m_stringParamValues;
    QHash<QString, QVariantMap> m_dataChannels;

    /** An "image" setting as the script sees it (MatrixImage): its frames,
     *  decoded once and handed over as ArrayBuffers, kept until the
     *  setting changes -- not rebuilt every tick. */
    struct ImageParam
    {
        QString value;
        QJSValue js;
    };
    mutable QHash<QString, ImageParam> m_imageParams;
    QJSValue imageParamObject(const QString &name, const QString &value) const;

    // Followspot position handoff (pan/tilt degrees, keyed by fixture id):
    //   m_lastSpotIn   — injected by the runner before runTick() (resume source)
    //   m_lastIntentDeg — captured during parseIntents() (what the script wrote)
    // Both touched on the main thread only.
    QHash<quint32, QPointF>    m_lastSpotIn;
    mutable QHash<quint32, QPointF> m_lastIntentDeg;

    mutable QMutex   m_mutex;
    QList<DmxWrite>  m_lastResults;
    bool             m_lastFrameEmpty = false; //!< last tick drove nothing (idle hint)
    bool             m_oneShotDone = false;     //!< it has run as many times as it runs (EffectRuns)
    bool             m_endsItsHit = false;      //!< setEndsItsHit()
    int              m_overHit = 0;             //!< setOverHit()
    bool             m_scriptRelease = false;   //!< the script's own onFinish is "release"
    int              m_runIndex = 0;            //!< which run a repeating one-shot script is on
    int              m_runLenMs = 0;            //!< this tick's run length (resolvedDurationMs())
    /** Whole cycles (a script's cycleParam, run Once or N times): where the
     *  run ends in _time's units, counted from m_cycleStart -- its runs over
     *  its rate; < 0 when it doesn't end by cycles. The tick that reaches
     *  it plays the wave exactly there (m_cycleDone) and is the last. */
    mutable double   m_cycleEnd = -1.0;
    mutable double   m_cycleStart = -1.0;       //!< < 0: not yet (the first tick sets it)
    mutable bool     m_cycleDone = false;
    double           m_cycleRate = 0.0;         //!< the wave's rate (cycles per _time unit) when m_cycleEnd >= 0
    int              m_cycleRuns = 0;           //!< how many cycles each head plays then
    /** Steps (a script's runSteps, run Once or N times, Length on auto): how
     *  many it plays, 0 when it doesn't end by them; how far through them it
     *  is, added up tick by tick so a new speed or clock carries on from
     *  there; and the clock (and its reading) the last tick counted on. */
    int              m_stepRuns = 0;
    mutable double   m_stepsPlayed = 0.0;
    mutable double   m_stepLast = 0.0;
    mutable int      m_stepClock = 0;           //!< 0: none yet, 1: _time, 2: the beat
    mutable bool     m_stepsDone = false;
    /** Steps a beat (@p onBeat) or a _time unit, by the params now; 0: none. */
    double stepRate(bool onBeat) const;
    /** Whole cycles with the host's spread: the spread is each head's start
     *  delay, not a cut into its wave (every head plays floor to floor).
     *  Cycles since the run started, as this tick's inputs counted them;
     *  < 0 when no head is delayed. runTick() hands each head its phase. */
    mutable double   m_delayCycles = -1.0;
    bool             m_phaseDelayed = false;    //!< the cells' "phase" holds a delayed one, not m_cellPhase
    QVector<double>  m_cellPhase;               //!< each cell's spread phase (cycles), as last worked out
    double           m_cellPhaseMax = 0.0;      //!< the largest of them
    /** Start the run again from its beginning (a changed Runs setting). */
    void restartRun();
    /** The scenes the last tick played (scene ids): what the runner tells
     *  a starting scene its effect has drawn for (EffectScriptRunner). */
    QList<quint32>   m_tickedScenes;
    /** The cue / chase step's length, once found (it does not change while
     *  this plays), and when it was last looked for: the look-up walks every
     *  function, so not on every tick. */
    mutable int      m_cueLenMs = 0;
    mutable qint64   m_cueLookedMs = -1;
    /** Where @p el ms is in a run of @p len ms, 0..1, the last run ending on 1. */
    static double runPhase(qint64 el, int len, int runs);

    /** Resolved run length (ms) of one run: Look override → cue/chase
     *  timing (per syncTo) → the script's naturalDurationMs. See
     *  docs/design/EFFECT_LIFECYCLE_DESIGN.md. */
    int resolvedDurationMs() const;
    /** The cue's or chase step's time (ms), per the script's syncTo; 0: it
     *  has none. */
    int cueTimeMs() const;
    /** How it runs (EffectRuns), with the script's own for what isn't set.
     *  A ball that Stays where it lands goes on until its layer goes. */
    EffectRuns::Settings runSettings() const;

    bool             m_fadingOut = false;   //!< in a release fade after the look stopped
    uint             m_fadeOutMs = 0;
    qint64           m_fadeOutStartMs = 0;  //!< m_elapsed.elapsed() when the fade began

    /* The depth fade (fadeDepthIn()): from m_depthFrom to m_depthTo over
       m_depthMs from m_depthStartMs, on m_depthClock -- its own, as
       m_elapsed starts again with every run of a Once effect. */
    bool             m_depthFade = false;
    float            m_depthFrom = 1.0f;
    float            m_depthTo = 1.0f;
    qint64           m_depthStartMs = 0;
    uint             m_depthMs = 0;
    int              m_depthShape = 0;      //!< setDepthShape()
    qint64           m_waitEndMs = -1;      //!< on m_depthClock: the wait before a run that ends; -1: none
    ShowClock        m_depthClock;
    qint64           m_depthTestMs = -1;    //!< setDepthClock()
    /* A release that goes both ways (startFadeOut(down, up, keys)): the
       channels in m_upKeys go from m_depthFrom to 0 over m_depthUpMs. */
    bool             m_splitRelease = false;
    uint             m_depthUpMs = 0;
    QSet<quint64>    m_upKeys;
    QHash<quint32, QByteArray> m_before;    //!< setBefore()
    QHash<quint64, PaletteFade> m_letGoOn;  //!< letGoOn(), in a split release
    uint             m_letGoMs = 0;         //!< ...till the last of them is over
    float rampDepth(uint ms) const;
    float upDepth() const;

    float m_envelope = 1.0f; //!< host-scene actuation level, applied per tick
    QString m_wledEffect;    //!< QLCPalette::wledEffect(), at construction

    /* The follow spot (followspot.js): each head's beam width on its
       subject (FollowSpotFraming, the one formula the pad and footer use)
       goes to the script as sceneTarget.beamWidth, and a change to what
       sizes the beam re-aims the heads for a few ticks, and on while their
       beams still move -- each head's aim
       follows the beam it has (MonitorProperties::targetAimPointFor()), a
       frame or two after the zoom is written -- never cutting a fade
       already running. Main thread, no allocation. */
    void syncFollowBeam(Scene *sc);
    bool m_isFollowSpot = false;
    bool m_framed = false;          ///< AimSolver::sceneFramesSubject(), this tick
    FollowSpotFraming::Look m_followLook;
    FollowSpotFraming::Pad m_followPad;
    double m_beamSig[7] = { -1.0, -1.0, -1.0, -1.0, -1.0, -1.0, -1.0 };
    int m_reaimTicks = 0;
    double m_beamsNow = -1.0;       ///< the heads' beam angles summed, last tick (-1: none yet)
    int m_beamsOf = 0;              ///< ...over this many fixtures

    /* The scene's transitions, for each cell: a look arriving by a wipe brings
       its effect in by the same wipe (envelopeFor()). */
    float envelopeFor(quint32 fid, int head) const;
    SceneTransition m_transitionIn, m_transitionOut;   //!< the scene's, this tick
    TransitionMap m_transitionMapIn, m_transitionMapOut;
    bool m_transitionMapInBuilt = false, m_transitionMapOutBuilt = false;
    uint m_sceneElapsed = 0;                           //!< ms since the scene started
    bool m_sceneRunning = false;

    //!< look's master Dimmer (0..1, 1.0 if none), rebuilt each runTick(). Applied
    //!< host-side to effect colour output on fixtures WITHOUT a master intensity
    //!< channel, so a colour effect respects the look's Dimmer palette. Fixtures
    //!< that HAVE a master dimmer already carry it on that channel (via the scene
    //!< base), so their colour is not additionally scaled (would double-dim).
    float m_lookDimmer = 1.0f;
    //!< The same, per fixture, while it plays more than one scene: each
    //!< fixture dimmed by its own scene's Dimmer (empty with one scene).
    QHash<quint32, float> m_lookDimmerOf;

    //!< scene base DMX per (fixtureId<<32|channel), worked out on the first
    //!< read of a tick (ensureSceneBaseValues()); the high-water mark of how
    //!< many entries it took, so it is not grown from nothing every time
    mutable QHash<quint64, uchar> m_sceneBaseValues;
    mutable bool m_sceneBaseBuilt = false;
    bool m_sceneBaseArmed = false;      //!< a tick has asked for them
    mutable int m_sceneBaseHint = 0;
    /* Kept from tick to tick while nothing they come from has changed:
       QLCPalette::lookRevision(), the scenes and their palettes in order
       (m_sceneBaseKey) the same, every look that aims (an Aim or Formation
       follows targets and the rig) pointing to the same values as when
       they were worked out (m_sceneBaseAims), and at most kSceneBaseMaxAge
       ticks old, so a change nothing told us of shows within half a
       second. */
    quint32 m_sceneBaseRevision = 0;
    QVector<quint32> m_sceneBaseKey;
    mutable QVector<QList<SceneValue>> m_sceneBaseAims;
    /** An Aim or Formation: its values follow targets and the rig. */
    static bool pointsSomewhere(const QLCPalette *p);
    /** What palette @p p gives the scene's groups, then its fixtures. */
    QList<SceneValue> paletteBase(Scene *scene, QLCPalette *p, const QList<quint32> &groups,
                                  const QList<quint32> &fixtures, const QList<quint32> &orderedPalettes) const;
    /** Every aiming look's values now, in the order buildSceneBaseValues()
     *  meets them. */
    QVector<QList<SceneValue>> sceneBaseAims() const;
    int m_sceneBaseAge = 0;
    static constexpr int kSceneBaseMaxAge = 25;
    /** The scenes it plays, the one it is bound to last, each followed by
     *  its palettes in order (Scene::runtimePalettes()). */
    QVector<quint32> sceneBaseKey() const;
    //!< how many writes the LAST tick made (parseIntents() reserves that
    //!< many, rather than growing from nothing)
    mutable int m_writeHint = 0;
};

#endif // EFFECTINSTANCE_H
