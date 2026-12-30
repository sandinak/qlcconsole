/*
  Q Light Controller Plus
  scene.h

  Copyright (C) Heikki Junnila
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

#ifndef SCENE_H
#define SCENE_H

#include <QMutex>
#include <atomic>
#include <climits>
#include <QHash>
#include <QList>
#include <QSet>

#include "genericfader.h"
#include "palettefade.h"
#include "fadechannel.h"
#include "scenevalue.h"
#include "scenetransition.h"
#include "dmxsource.h"
#include "function.h"
#include "fixture.h"
#include "fixturegroup.h"

class QXmlStreamReader;

/** @addtogroup engine_functions Functions
 * @{
 */

#define KXMLQLCFixtureValues QStringLiteral("FixtureVal")
#define KXMLQLCSceneChannelGroupsValues QStringLiteral("ChannelGroupsVal")

// Legacy: these do not contain ChannelGroups values
#define KXMLQLCSceneChannelGroups QStringLiteral("ChannelGroups")

/**
 * Scene encapsulates the values of selected channels from one or more fixture
 * instances. When a scene is started, the duration it takes for its channels
 * to reach their target values depends on the function's fade in speed setting.
 * For HTP channels, the fade out setting is also used when the scene is toggled off.
 * If the speed value is 0 seconds, scene values are set immediately and no
 * fading occurs. Otherwise values are always faded from what they currently
 * are, to the target values defined in the scene (with SceneValue instances).
 */
class Scene final : public Function, public DMXSource
{
    Q_OBJECT
    Q_DISABLE_COPY(Scene)

    /*********************************************************************
     * Initialization
     *********************************************************************/
public:
    enum SceneAttr
    {
        Intensity = Function::Intensity,
        ParentIntensity
    };

    /**
     * Construct a new scene function, with given parent object. If the
     * parent is not a Doc* object, the debug build asserts.
     *
     * @param doc The parent object who owns the scene
     */
    Scene(Doc* doc);

    /**
     * Destroy the scene
     */
    ~Scene();

    /** @reimp */
    QIcon getIcon() const override;

    /** @reimp */
    quint32 totalDuration() override;

private:
    quint32 m_legacyFadeBus;

    /*********************************************************************
     * Copying
     *********************************************************************/
public:
    /** @reimp */
    Function* createCopy(Doc* doc, bool addToDoc = true) override;

    /** @reimp */
    bool copyFrom(const Function* function) override;

    /*********************************************************************
     * Values
     *********************************************************************/
public:
    /**
     * Set the value of one fixture channel, using a predefined SceneValue
     */
    void setValue(const SceneValue& scv, bool blind = false, bool checkHTP = true);

    /**
     * Set the value of one fixture channel, specify parameters separately
     */
    void setValue(quint32 fxi, quint32 ch, uchar value);

    /**
     * Clear the value of one fixture channel
     */
    void unsetValue(quint32 fxi, quint32 ch);

    /**
     * Get the value of one fixture channel
     */
    uchar value(quint32 fxi, quint32 ch);

    /**
     * Verify if the given value belongs to the Scene
     */
    bool checkValue(SceneValue val);

    /**
     * Get a list of values in this scene
     */
    QList <SceneValue> values() const;

    /** @reimp */
    QList<quint32> components() const override;

    /**
     * Try to retrieve a RGB/CMY color if the Scene has RGB/CMY channels set.
     * A fixture ID can be specified to retrieve a single fixture color.
     * If none, an empty color will be returned.
     */
    QColor colorValue(quint32 fxi = Fixture::invalidId());

    /**
     * Clear all values
     */
    void clear();

    /**
     * Drop the running fader state (FadeChannel cache + m_fadersMap).
     * On the next tick Scene::write will re-initialize from m_values,
     * so the scene "snaps back" to whatever its current values say —
     * useful after a programmer edit was reverted via snapshot, where
     * the fader otherwise retains FadeChannels for the post-edit
     * values that don't match m_values anymore.
     */
    void resetRuntime();

    /** Re-resolve ONLY the position palettes (Aim/PanTilt) into the EXISTING
     *  fader map on the next write(), replacing pan/tilt channels in place.
     *  Unlike resetRuntime() this does NOT tear down dimmer/colour faders, so a
     *  live target move (joystick, 50 Hz) re-aims without flashing the LEDs.
     *  @p fadeMs: the heads move there over that time (a cue that changes
     *  the blocking, docs/design/BLOCKING.md); 0 = at once.
     *  @p keepRunningFades (the follow spot's beam-size re-aim): a head that
     *  is moving keeps doing so as it was -- a fade its time left, a
     *  transition's wait, a manual crossfade's morph -- toward the new aim;
     *  @p fadeMs only for one that is still. Every request since the last
     *  write must ask it. */
    void requestReaim(uint fadeMs = 0, bool keepRunningFades = false);
    /** requestReaim(@p fadeMs) as a cue starts, for a follow spot that stays
     *  up into it: a light that is out (in @p ua, before the cue lights
     *  anything) is there at once, one that is lit goes there. */
    void requestReaimFromDark(uint fadeMs, const QList<Universe *> &ua);
    /** One of its lights is on its way somewhere: pan or tilt still fading.
     *  Any thread. */
    struct AimUnderWay
    {
        quint32 fixture = UINT_MAX;     ///< that light, and its channels:
        QByteArray now, going;          ///< ... pan and tilt as they are, and where they end
    };
    bool isAimUnderWay(AimUnderWay *which = nullptr) const;

    /** Re-resolve ALL (non-Effect) palettes into the EXISTING fader map on the
     *  next write(), replacing their channels in place at 0-time.
     *
     *  This is what a programmer palette edit wants: resetRuntime() would drop
     *  the whole fader map and force a full rebuild — restarting the scene's
     *  fade-in, which reads as the rig blinking — and a slider drag fires an
     *  edit on every one of the 50 ticks per second. */
    void requestPaletteRefresh();

signals:
    void valueChanged(SceneValue scv);

protected:
    QMap <SceneValue, uchar> m_values;
    // mutable: const readers (values()/components()/saveXML()) must lock it too.
    // Guards BOTH m_values and m_fadersMap against the MasterTimer thread.
    mutable QMutex m_valueListMutex;
    bool m_reaimRequested = false;
    uint m_reaimFade = 0;           ///< requestReaim(fadeMs); guarded by m_valueListMutex
    bool m_reaimKeepFades = false;  ///< requestReaim(.., keepRunningFades); the same
    bool m_repaletteRequested = false;
    QSet<quint32> m_reaimDark;      ///< requestReaimFromDark()'s; the same
    QSet<quint32> m_startDark;      ///< a follow spot's lights that were out as it started
    /** With a follow spot look on a target: its lights that are out in @p ua. */
    QSet<quint32> followLightsOut(const QList<Universe *> &ua) const;

    /** A group the scene plays on changed its members (any group: the
     *  diff decides): the next write() lets go of who left and fades in
     *  who joined, the rest playing on. Under m_valueListMutex. */
    bool m_regroupRequested = false;
    /** The fixtures the scene's groups held when its faders were built (or
     *  last followed). Under m_valueListMutex. */
    QSet<quint32> m_groupMembers;
    /** Every fixture in the scene's groups, now. */
    QSet<quint32> groupMembers() const;
    /** m_regroupRequested, in write(): under m_valueListMutex. */
    void followGroupMembers(MasterTimer *timer, QList<Universe *> ua);

    /** Line of sight: the heads an Aim look with "Dim lights that can't see
     *  the target" has dimmed because something on stage is in their way
     *  (QLCPalette::dimWhenBlocked). Under m_valueListMutex, like the faders. */
    QSet<quint32> m_sightDimmed;
    /** What AimSolver::blockedDimmedFixtures() answered this tick: kept so
     *  its room is reused and a tick allocates nothing for it. Under
     *  m_valueListMutex. */
    QVector<quint32> m_sightBlocked;
    /** Look again, each tick, for heads that became blocked or clear, and
     *  fade their dimmers down or back. Holds m_valueListMutex. */
    void updateSightDim(QList<Universe *> ua);
    /** Fade one channel of the running scene to @p value over @p ms. */
    void fadeChannelTo(QList<Universe *> ua, quint32 fxi, quint32 channel, uchar value, uint ms);

    /**
     * Guards m_fixtures, m_fixtureGroups and m_palettes.
     *
     * write() reads all three on the MasterTimer thread when it builds the
     * fader map, while the GUI thread mutates them as the user drags palettes,
     * groups and fixtures onto a scene in the Programming tab. m_valueListMutex
     * cannot be reused for this: write() already holds it across the calls to
     * palettes()/fixtures()/fixtureGroups(), and it is a plain (non-recursive)
     * QMutex, so those accessors taking it would self-deadlock.
     *
     * Lock order is m_valueListMutex -> m_bindingsMutex. Nothing may take them
     * the other way round.
     */
    mutable QMutex m_bindingsMutex;

    /*********************************************************************
     * Channel Groups
     *********************************************************************/
public:
    /**
     * Associate a channel group to this Scene
     */
    void addChannelGroup(quint32 id);

    /**
     * Remove a previously associated channel group from this Scene
     */
    void removeChannelGroup(quint32 id);

    /**
     * Returns the list of Channel Groups associated to this Scene
     */
    QList<quint32> channelGroups();

    /**
     * Set the level of a channel group with the given id
     */
    void setChannelGroupLevel(quint32 id, uchar level);

    /**
     * Returns the list of Channel Groups levels
     */
    QList<uchar> channelGroupsLevels();

protected:
    QList <quint32> m_channelGroups;
    QList <uchar> m_channelGroupsLevels;

    /*********************************************************************
     * Fixtures
     *********************************************************************/
public slots:
    void slotFixtureRemoved(quint32 fxi_id) override;

private slots:
    /** A group's members changed: a running scene follows them. */
    void slotFixtureGroupChanged(quint32 id);

public:
    void addFixture(quint32 fixtureId);
    bool removeFixture(quint32 fixtureId);
    QList<quint32> fixtures() const;

private:
    QList<quint32> m_fixtures;

    /*********************************************************************
     * Fixture Groups
     *********************************************************************/
public:
    void addFixtureGroup(quint32 id);
    bool removeFixtureGroup(quint32 id);
    QList<quint32> fixtureGroups() const;

private:
    QList<quint32> m_fixtureGroups;

    /*********************************************************************
     * Look scope
     *********************************************************************/
public:
    /** Declared intent — which fixtures a look is FOR, as opposed to
     *  fixtureGroups()/fixtures() above (Targets), which are what it
     *  actually paints. Two different axes: scope is metadata for a human
     *  (or future tooling) to organise/filter by; Targets is what runs.
     *  Unset (the default) means "nobody's said" — distinct from
     *  WholeStage, which is an explicit statement of intent. */
    enum LookScope
    {
        ScopeUnset = 0,     //!< no scope declared yet
        ScopeWholeStage = 1,//!< explicitly "the whole rig", not a subpart
        ScopeGroup = 2      //!< a specific FixtureGroup (see lookScopeGroupId())
    };

    /** Set this look's declared scope. @a groupId is only meaningful (and
     *  only stored) when @a scope is ScopeGroup. */
    void setLookScope(LookScope scope, quint32 groupId = FixtureGroup::invalidId());

    LookScope lookScope() const;

    /** The FixtureGroup this look is scoped to, or FixtureGroup::invalidId()
     *  when lookScope() isn't ScopeGroup. */
    quint32 lookScopeGroupId() const;

private:
    LookScope m_lookScope = ScopeUnset;
    quint32 m_lookScopeGroupId = FixtureGroup::invalidId();

    /*********************************************************************
     * Transitions
     *********************************************************************/
public:
    /** How the whole look arrives when the scene starts, and leaves when it
     *  stops: each fixture head at its own moment (a wipe across the stage,
     *  from the centre, a dissolve, along each bar) -- or None, the scene's
     *  own fade as always. An active transition takes the place of the fade
     *  time; effects in the look follow it too. Not in Beats tempo. */
    SceneTransition transitionIn() const { return m_transitionIn; }
    void setTransitionIn(const SceneTransition &t) { m_transitionIn = t; }
    SceneTransition transitionOut() const { return m_transitionOut; }
    void setTransitionOut(const SceneTransition &t) { m_transitionOut = t; }

    /** The fixtures a transition places: the look's groups' and its own. */
    QList<quint32> transitionFixtures() const;

private:
    SceneTransition m_transitionIn;
    SceneTransition m_transitionOut;
    TransitionMap m_transitionMapIn;        ///< built as the scene starts
    bool m_applyTransitionIn = false;       ///< processValue(): this is the start
    /** One "time to the next beat" for every channel a Beats scene lays on
        in one go (beatOffsetForThisPass()). It is read off the wall clock:
        read per channel, a millisecond tick between two channels gave them
        different fades (168 169 169 a frame later). INT_MIN: not in a pass. */
    int m_passBeatOffset = INT_MIN;
    /** The effects it starts with that have not drawn yet (MasterTimer
        thread): its faders hold off until each has (EffectScriptRunner::
        hasDrawn()), at most kEffectHoldMs, so the look never shows bare for
        the frame or two before its effect's first -- a Breathe at 20%
        flashed the 20% before it started at its floor. */
    QList<quint32> m_effectsToDraw;
    void holdForEffects();
    quint32 m_effectHoldFrom = 0;           ///< elapsed() when the hold began

    /*********************************************************************
     * Palettes
     *********************************************************************/
public:
    void addPalette(quint32 id);
    bool removePalette(quint32 id);
    QList<quint32> palettes() const;

    /** Reorder the attached palettes to match @a orderedIds. Ids not currently
     *  attached are ignored; any attached id absent from @a orderedIds is kept,
     *  appended in its previous relative order. Palette order is PRECEDENCE:
     *  later entries override earlier ones on channels they share — this is the
     *  same order saveXML(), Scene::write() and the EffectScriptRunner apply
     *  palettes/effects in. Returns true if the order actually changed. */
    bool reorderPalettes(const QList<quint32> &orderedIds);

    /** Each look in @a map played by its new id instead, in the same place
     *  (order, fade, what it leaves out, what it lays out over): a copy that
     *  owns copies of its looks (UX-69). Ids not in @a map stay. */
    void remapPalettes(const QHash<quint32, quint32> &map);

    /** Per-look fade override (milliseconds), separate fade-IN and fade-OUT.
     *  A palette applied to this scene fades its channels over the step/scene
     *  fade by default; an explicit override here applies ONLY to that
     *  palette's channels, letting (say) colour snap in while movers glide, or
     *  a look punch in fast and release slow (a "pulse"). -1 = no override for
     *  that direction (falls back to the step/scene fade); 0 is a valid
     *  override meaning "snap instantly".
     *
     *  On an EFFECT palette it is the effect's depth fade
     *  (EffectScriptRunner): its depth comes up over the fade-in when the
     *  effect starts and goes over the fade-out when it is released.
     *  FadeFollow (only on an effect: a Show Tree effect that follows its
     *  cue) is the fade this scene is started / stopped with. */
    static constexpr int FadeFollow = -2;
    using PaletteFade = ::PaletteFade;

    /** The fade in / out times alone: its wait and its curve stay. */
    void setPaletteFade(quint32 paletteId, int fadeInMs, int fadeOutMs);
    /** All of a look's timing: times, wait and curve. */
    void setPaletteFade(quint32 paletteId, const PaletteFade &fade);
    PaletteFade paletteFade(quint32 paletteId) const;

    /** The per-look fade-in / fade-out override for @a paletteId in ms, or -1
     *  if none is set for that direction. */
    int paletteFadeIn(quint32 paletteId) const;
    int paletteFadeOut(quint32 paletteId) const;

    /** How each pan and tilt its looks set comes in when it starts on
     *  @p fadeIn and @p shape: that look's own time, wait and curve where it
     *  has them (EffectInstance::upKey(fixture, channel) -> as played, in
     *  ms). @p beatMs: the scene's times are in beats of that; 0: in ms. */
    QHash<quint64, PaletteFade> positionFades(uint fadeIn, int shape, int beatMs = 0) const;

    /** Snapshot of all per-palette fade overrides, keyed by palette id. Only
     *  palettes with an explicit override in either direction appear. */
    QHash<quint32, PaletteFade> paletteFades() const;

    /** A palette being TRIED ON this look: the Programming tab's look editor
     *  editing a palette the look doesn't have. It plays over the look's own
     *  (see runtimePalettes(): it wins what it drives) and is never saved,
     *  copied, or listed by palettes(). invalidId() clears it. Effect palettes
     *  are not tried on -- the EffectScriptRunner owns those. */
    void setTrialPalette(quint32 id);
    quint32 trialPalette() const;

    /** What actually plays: palettes(), with the trial palette if it isn't
     *  already one of them -- a Colour as colour 1, anything else as the
     *  lowest of the look's own (above the first effect), so it shows by the
     *  stacking rules. Scene::write, the effects and the rig view resolve
     *  this. */
    QList<quint32> runtimePalettes() const;

    /*********************************************************************
     * What a look leaves out, and what it lays out over (the Show Tree)
     *********************************************************************/
public:
    /** Fixtures look @a paletteId does NOT write in this scene: a lower
     *  layer sets that attribute there (a child layer, or two layers that
     *  overlap -- docs/design/SHOW_TREE_DESIGN.md §3.5), and this scene's value must
     *  not show through it (a lower intensity would, by HTP). Honoured
     *  where the fader map is built (write(), under m_valueListMutex), by an
     *  effect (EffectInstance), by an Aim on a line (AimSolver::aimHeads)
     *  and by CueOutput: each leaves those fixtures out, and lays out over
     *  what is left. An effect still reads the scene's own looks on them
     *  as its base. An empty list clears it. Meant for generated scenes,
     *  set before they run; any thread (guarded by m_bindingsMutex). */
    void setExcludedFixtures(quint32 paletteId, const QList<quint32> &fixtures);
    QList<quint32> excludedFixtures(quint32 paletteId) const;
    /** Every look's exclusions, by palette id. */
    QHash<quint32, QList<quint32> > excludedFixtures() const;

    /** What look @a paletteId lays out over when it is ONE formation or ONE
     *  effect with other scenes (a cue-level aim or effect across layers,
     *  docs/design/SHOW_TREE_DESIGN.md D10/D17): an Aim on a line numbers its heads
     *  over all of these, an effect lays its cells over all of them; this
     *  scene still writes only its own targets. Empty: its own targets. */
    struct LayoutSpan
    {
        QList<quint32> groups;
        QList<quint32> fixtures;
        bool isEmpty() const { return groups.isEmpty() && fixtures.isEmpty(); }
        bool operator==(const LayoutSpan &o) const { return groups == o.groups && fixtures == o.fixtures; }
    };
    void setLayoutSpan(quint32 paletteId, const LayoutSpan &span);
    LayoutSpan layoutSpan(quint32 paletteId) const;
    QHash<quint32, LayoutSpan> layoutSpans() const;

    /** An effect runs across all this scene lights as the rig stands on the
     *  plot, seen this way: a cue's layer on a Stage Group, whose lights
     *  are in no fixture group. Set before it runs. NoPlotView unless set. */
    void setPlotView(FixtureGroup::PlotView view) { m_plotView.store(int(view)); }
    FixtureGroup::PlotView plotView() const { return FixtureGroup::PlotView(m_plotView.load()); }

    /** The fixtures look @a paletteId lays out over, once each and in look
     *  order: its span's (else the scene's own) groups' members, then its
     *  fixtures, less the ones it leaves out. */
    QList<quint32> layoutFixtures(quint32 paletteId) const;
    /** The groups look @a paletteId lays out over: its span's, else the
     *  scene's own. */
    QList<quint32> layoutGroups(quint32 paletteId) const;
    /** The fixtures look @a paletteId writes: the scene's own targets'
     *  fixtures, less the ones it leaves out. */
    QList<quint32> writtenFixtures(quint32 paletteId) const;
    /** The same two into @a into (cleared first), for the playback tick:
     *  once @a into has grown to the size it needs, nothing is allocated. */
    void layoutFixtures(quint32 paletteId, QList<quint32> &into) const;
    void writtenFixtures(quint32 paletteId, QList<quint32> &into) const;

    /** Where an effect of this scene takes a left-out fixture's base level
     *  from (owner 2026-12-18): the scenes of the same cue that light it
     *  instead -- a child layer's, a lower overlapping layer's. A dimmer
     *  effect then scales that light's own level, not this scene's look
     *  it leaves out. Several when the scene plays in several cues (it
     *  tracks on): EffectInstance takes the last one that is running.
     *  Set by the Show Tree's bake, and again as a show is opened
     *  (ShowTreeController::learnLayerScenes()); never saved and not part of what the
     *  scene plays (a child's new level doesn't make the parent a new
     *  scene, so its effect plays on); any thread (m_bindingsMutex). */
    void addBaseScene(quint32 fixtureId, quint32 sceneId);
    QList<quint32> baseScenes(quint32 fixtureId) const;
    QHash<quint32, QList<quint32> > baseScenes() const;

private:
    /** Both guarded by m_bindingsMutex. */
    QHash<quint32, QList<quint32> > m_excluded;
    QHash<quint32, LayoutSpan> m_layoutSpans;
    std::atomic<int> m_plotView{int(FixtureGroup::NoPlotView)};
    /** addBaseScene(); m_bindingsMutex. */
    QHash<quint32, QList<quint32> > m_baseScenes;

private:
    QList<quint32> m_palettes;
    /** See setTrialPalette(); guarded by m_bindingsMutex, never saved. */
    quint32 m_trialPalette = 0xFFFFFFFF;
    /** paletteId -> fade override (see setPaletteFade). Guarded by
     *  m_bindingsMutex like m_palettes. */
    QHash<quint32, PaletteFade> m_paletteFade;

    /*********************************************************************
     * Load & Save
     *********************************************************************/
public:
    /** @reimp */
    bool saveXML(QXmlStreamWriter *doc) const override;

    /** @reimp */
    bool loadXML(QXmlStreamReader &root) override;

    /** @reimp */
    void postLoad() override;

private:
    static bool saveXMLFixtureValues(QXmlStreamWriter* doc, quint32 fixtureID, QStringList const& values);

    /*********************************************************************
     * Flash
     *********************************************************************/
public:
    /** @reimp */
    void flash(MasterTimer *timer, bool shouldOverride, bool forceLTP) override;

    /** @reimp */
    void unFlash(MasterTimer *timer) override;

    /** @reimp from DMXSource */
    void writeDMX(MasterTimer *timer, QList<Universe*> ua) override;

private:
    /** The channels a flash writes: baked values, then the looks on top, as
     *  write() lays them out. Caller holds m_valueListMutex. */
    QList<SceneValue> flashValuesLocked() const;

    bool m_flashOverrides;
    bool m_flashForceLTP;
    /** Show only: the stamp of the hand that pressed the flash */
    std::atomic<quint32> m_flashStamp { 0 };

    /*********************************************************************
     * Running
     *********************************************************************/
public:
    /** @reimp */
    void write(MasterTimer *timer, QList<Universe*> ua) override;

    /** @reimp */
    void postRun(MasterTimer *timer, QList<Universe*> ua) override;

    /** @reimp */
    void setPause(bool enable) override;

    /** The scene being edited wins on stage (the Show Tree's Design-mode
     *  preview): its faders go above the Auto ones (Universe::Override) and
     *  write every channel LTP, so a dimmer edited down shows under a cue
     *  running at full (HTP would keep the higher). The other channels stay
     *  whatever else plays them. Off again: back to its own priority and
     *  HTP, in place -- the scene keeps running if something else holds it,
     *  and a fade-out then ends in what plays underneath. Any thread; the
     *  DMX thread applies it at the next write. */
    void setEditOverride(bool on);
    bool editOverride() const;

    /** The scene comes and goes at once: no fade of its own, of a look's or
     *  of a transition, in or out, and its effects start and end with it (a
     *  persistent one is not kept). For Replay in Design, which puts the
     *  stage back to the look before a cue and then plays the cue
     *  (ShowTreeController::replay()). Any thread; read as the scene starts
     *  and as it stops. */
    void setSnap(bool on) { m_snap = on; }
    bool snap() const { return m_snap; }

    /** The edit's preview (setEditOverride()) plays each look's own wait
     *  too, as a GO does: Replay again. Read as the scene starts. */
    void setPlayWaits(bool on) { m_playWaits = on; }
    bool playWaits() const { return m_playWaits; }

    /** Put this scene's faders on top of the others at their priority, so
     *  it wins an LTP channel it shares with a scene that started after it.
     *  A cue list does this for its cue's members, in the cue's order, when
     *  the cue starts: a member that kept running from the cue before
     *  would otherwise stay under the ones the cue started (a cue that
     *  mixes, docs/design/SHOW_TREE_DESIGN.md). DMX thread. */
    void raiseFaders(QList<Universe *> ua);
    /** raiseFaders() at the next few writes, from any thread: a scene
     *  started this moment asks for its faders a write or two from now. A
     *  previewed hit's, when the cue under it starts after it. */
    void requestRaise() { m_raiseWrites = 4; }

    /** A hit's scene with a colour and no intensity (Collection::preRun()):
     *  on a light with no dimmer of its own a colour alone is a level, full.
     *  Here it is not: a light nothing but the hit's own scenes @a hitScenes
     *  has up stays dark, and takes the colour once something lights it. Set
     *  before each start; over as the scene stops. */
    void setColourOnly(bool on, const QSet<quint32> &hitScenes = QSet<quint32>());

private:
    /** Bring the faders in line with setEditOverride(). Under
     *  m_valueListMutex. */
    void applyEditOverride(QList<Universe *> ua);
    int editFaderPriority() const;
    /** setEditOverride() is on, or the scene plays on an Override track of
     *  a Show (its fadePriority() is Universe::Override). */
    bool overrideWanted() const;

    std::atomic<bool> m_editOverride { false };
    std::atomic<bool> m_snap { false };
    std::atomic<bool> m_playWaits { false };
    std::atomic<int> m_raiseWrites { 0 };   //!< requestRaise(): writes left
    bool m_editOverrideApplied = false;   //!< what the faders were built with
    /** Played by an override hit (its fadePriority() is
     *  Universe::HitOverride as its faders are built): they mix over what
     *  plays (GenericFader::startOverrideMix) and are let go of back to it. */
    bool m_hitOverrideApplied = false;

    /** setColourOnly(), under m_valueListMutex: whose scenes don't count as
     *  light, and what waits for a light to be lit (value, fade in). */
    bool isUnlit(const QList<Universe *> &ua, quint32 fixtureId) const;
    bool m_colourOnly = false;
    QSet<quint32> m_colourOnlyScenes;
    QHash<quint32, QList<QPair<SceneValue, PaletteFade> > > m_unlit;

private:
    /** Internal helper method to abtract Scene value processing */
    void processValue(MasterTimer *timer, QList<Universe*> ua, const PaletteFade &fade, SceneValue &scv);
    /** Look @p paletteId's fade in as it plays now: its own time, wait and
     *  curve where set in @p set, else @p fadeIn and @p shape. */
    static PaletteFade playedFadeIn(const PaletteFade &set, uint fadeIn, int shape);

    /** Check whether a fade out is needed and cleanup faders */
    void handleFadersEnd(MasterTimer* timer);

    /*********************************************************************
     * Attributes
     *********************************************************************/
public:
    /** @reimp */
    int adjustAttribute(qreal fraction, int attributeId) override;

    /*************************************************************************
     * Blending
     *************************************************************************/
public:
    /** @reimp */
    void setBlendMode(Universe::BlendMode mode) override;

    /** Get/Set the ID of a Function to blend from.
     *  When preparing the faders of this Scene,
     *  blend function ID will be taken into account
     *  to blend channels from a value to another */
    quint32 blendFunctionID() const;
    void setBlendFunctionID(quint32 fid);

protected:
    quint32 m_blendFunctionID;
};

/** @} */

#endif
