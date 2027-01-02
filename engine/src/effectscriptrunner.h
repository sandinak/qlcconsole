/*
  Q Light Controller Plus
  effectscriptrunner.h

  Owns all active EffectInstances and drives the effect engine:
    - registers as a DMXSource (writes pre-computed results every tick)
    - creates/destroys instances as scenes start/stop
    - subscribes to InputOutputMap to feed joystick/MIDI/OSC values into
      the correct input slots
    - runs a ~50 Hz QTimer on the main thread to call instance.runTick()
      (QJSEngine must stay on the main thread)

  Licensed under the Apache License, Version 2.0 (the "License");
*/

#ifndef EFFECTSCRIPTRUNNER_H
#define EFFECTSCRIPTRUNNER_H

#include <QObject>
#include <QVector>
#include <atomic>
#include <memory>
#include "qlcengine_export.h"
#include <QHash>
#include <QList>
#include <QMutex>
#include <QSet>
#include <QPointF>
#include <QTimer>
#include <QElapsedTimer>
#include <functional>
#include <QSharedPointer>
#include <QVariantMap>

#include "followspotframing.h"
#include "dmxsource.h"
#include "effectinstance.h"   // EffectInstance::DmxWrite is held by value below
#include "effectscriptcache.h"
#include "effectpresetcache.h"
#include "showclock.h"
#include "stagebeams.h"
#include "outputtape.h"
#include "genericfader.h"
#include "shareddimmer.h"

class AudioCapture;
class Doc;

class QLC_ENGINE_EXPORT EffectScriptRunner final : public QObject, public DMXSource
{
    /** Show only: a scene's gate and stamp (Function::previewGate(),
     *  Function::showStamp()) */
    typedef QPair<std::shared_ptr<std::atomic<bool> >, std::shared_ptr<std::atomic<quint32> > > SceneGate;

    Q_OBJECT

public:
    /** Several effects' writes to one channel, layered: colours set it, a
     *  dimmer on a head with no dimmer channel scales what's set (see
     *  EffectInstance::DmxWrite::scale). One write per channel back.
     *
     *  With @p shared: the dimmers among them that a ring is over by some of
     *  their cells (DmxWrite::shared), and every cell of those: the ones no
     *  effect writes are written too, as what is under them. */
    static QList<EffectInstance::DmxWrite> composeWrites(const QList<EffectInstance::DmxWrite> &writes,
                                                         const Doc *doc = nullptr,
                                                         QVector<SharedDimmer> *shared = nullptr);
private:
    /** composeWrites()'s: the cells of each of @p shared, @p dimmers their
     *  dimmers' places in @p composed. */
    static void fillCells(QList<EffectInstance::DmxWrite> &composed, const QVector<int> &dimmers,
                          const Doc *doc, QVector<SharedDimmer> &shared);
public:

    explicit EffectScriptRunner(Doc *doc);
    ~EffectScriptRunner() override;

    /** Script discovery cache (also used by the UI for listing scripts). */
    EffectScriptCache *cache() { return &m_cache; }

    /** Effect looks that would not start when their scene ran, and why --
     *  for the readiness footer; an effect look that cannot run otherwise
     *  just does nothing. */
    QHash<quint32, QString> failures() const;

    /** Preset discovery cache (named configs over the scripts; UI listing). */
    EffectPresetCache *presetCache() { return &m_presetCache; }

    // DMXSource
    void writeDMX(MasterTimer *timer, QList<Universe*> universes) override;

    /** How many moving beams have been worked out for the effects that react
     *  to them (StageBeams): none while no Catch plays. */
    quint64 beamsWorkedOut() const { return m_stageBeams.workedOut(); }

    /** A scene with an effect is about to write its first frame: what the
     *  stage looked like before it, kept for an effect that reacts to beams
     *  (StageBeams::keep()), and where the past ends for one that plays it
     *  back (OutputTape::mark()). MasterTimer thread. */
    void keepStage(const QList<Universe *> &universes)
    {
        m_stageBeams.keep(universes, ShowClock::nowMs());
        m_tape.mark(ShowClock::nowMs());
    }

    /** The show's last seconds (Rewind, Freeze, Stutter, Echo): recorded only
     *  while the show has one of those. */
    const OutputTape &tape() const { return m_tape; }

    /** STOP ALL: every effect ends now, one already fading out with its look
     *  too, with no fade. Main thread. */
    void stopAtOnce();

public slots:
    void slotFunctionStarted(quint32 fid);
    void slotFunctionStopped(quint32 fid);
    /** A running scene started again by @p sourceId (the next cue, a hit
     *  fired again): its runs that end start afresh -- unless a Show Tree
     *  cue only tracks the effect through (ShowTreeController::
     *  effectOnlyTracked()). */
    void slotFunctionStartedAgain(quint32 fid, quint32 sourceId);

    /** Where the Once / N-times effects of function @p fid stand: -1 it has
     *  none (a collection's scenes are looked through), 0 at least one is
     *  still running, 1 every one has finished. Main thread. */
    int oneShotState(quint32 fid) const;
    /** Whether function @p fid has an effect that ends by itself (Runs Once,
     *  N times), running or not (a collection's scenes are looked through). */
    bool hasOneShot(quint32 fid) const;

    /** One cycle of the longest looping wave function @p fid plays now, in
     *  ms (a Breathe: floor to floor); 0 when it plays none. Main thread. */
    int cycleMs(quint32 fid) const;

    /** Start the finished Once / N-times effects of @p fid again -- a toggle
     *  button pressed after its breath ended. Returns true when any restarted. */
    bool restartOneShots(quint32 fid);
    /** A Function was deleted from the Doc. A running one was stopped first
        (functionStopped); this covers one that was not being ticked, which
        would otherwise strand its effect instances (leak + stuck Override DMX). */
    void slotFunctionRemoved(quint32 fid);
    /** Workspace cleared — drop every instance. */
    void slotDocCleared();

    /** An Effect look was deleted — discard any engine parked for it. */
    void slotPaletteRemoved(quint32 paletteId);

    /** Re-scan a running scene's palettes and recreate Effect instances.
     *  Call this whenever a scene's palette list changes without a stop/start. */
    void syncScene(quint32 sceneId);

    /** Push an Effect palette's edited param values onto its LIVE instance
     *  without recreating it (preserves JS state). Main thread only. No-op if the
     *  palette has no running instance. */
    void updateEffectParams(quint32 paletteId);

    /** Play effect @p paletteId again from its start, its scene staying up:
     *  one that ends (Once, N times), playing only for an editor's preview.
     *  False for any other. Main thread. */
    bool refireForEdit(quint32 paletteId);

    /** Scenes held off stage (the Show Tree's preview over a running list,
     *  ShowTreeController::runHeldOffStage()): an effect playing only for
     *  them draws nothing until they are let go of. It keeps running, so
     *  it comes back where it would be. Main thread. */
    void setScenesOffStage(const QSet<quint32> &sceneIds);

    /** The board's Effect size fader (ControlMap::EffectSizeTarget, board
     *  Q355): every playing effect goes this far (0..1) over what is under
     *  it, times its own depth (a fade in or out). 1, the default: as
     *  made. Not saved: a fader's place. Main thread. */
    void setSizeMaster(float size);
    float sizeMaster() const { return m_sizeMaster; }

public:
    /*********************************************************************
     * Live overrides (a VC control, docs/design/VC_EFFECT_CONTROLS.md):
     * a value over the palette's on the effect's RUNNING instance, gone
     * when it stops. Main thread.
     *********************************************************************/
    /** Whether effect @p paletteId plays now (an instance, not releasing). */
    bool isPlaying(quint32 paletteId) const;
    /** Play @p param of effect @p paletteId at @p value (a script param, or
     *  EffectInstance::spreadOverrideKey() / hueOverrideKey()); false when
     *  it doesn't play. */
    bool setParamOverride(quint32 paletteId, const QString &param, double value);
    /** Back to the palette's value. */
    void clearParamOverride(quint32 paletteId, const QString &param);
    /** The overrides on effect @p paletteId now (empty: none, or not playing). */
    QHash<QString, double> paramOverrides(quint32 paletteId) const;
    /** What @p param plays at now; @p ok false when it doesn't play or has
     *  no such param. */
    double paramValue(quint32 paletteId, const QString &param, bool *ok = nullptr) const;
    /** The follow spot's beam as the pad has it for this run (a playing
     *  followspot effect @p paletteId; EffectInstance::setFollowSpotPad()).
     *  False when it doesn't play. Main thread. */
    bool setFollowSpotPad(quint32 paletteId, const FollowSpotFraming::Pad &pad);
    bool followSpotPad(quint32 paletteId, FollowSpotFraming::Pad &pad) const;
    /** A playing follow spot's size as it plays (its look's values, any
     *  live control's over them) and the pad's, in one look-up. False when
     *  it doesn't play. */
    bool followSpotSize(quint32 paletteId, FollowSpotFraming::Look &look, FollowSpotFraming::Pad &pad) const;
    /** The script's params of a playing effect (empty: not playing). */
    QList<EffectScript::ParamDef> paramDefs(quint32 paletteId) const;
    /** The scene a playing effect plays in (invalid: not playing). */
    quint32 sceneOf(quint32 paletteId) const;

    /** Whether effect @p paletteId has drawn a frame for scene @p sceneId
     *  yet, or won't (it failed to start): until then the scene holds its
     *  own output, so the look never shows bare under its effect for a
     *  frame or two (a Breathe at 20% flashed the 20% first). Any thread:
     *  the scene asks from the MasterTimer's. */
    bool hasDrawn(quint32 sceneId, quint32 paletteId) const;

    /*********************************************************************
     * Idle rate: script effects tick at 50 Hz to feed the output and the
     * views. In Design, with no output reaching a device (every output
     * patch pending, held or absent: away from the rig's network) and
     * nothing on screen drawing the output live, they tick at 5 Hz
     * instead. Their time is the clock's, so a frame is where it would
     * have been; the full rate is back the moment an output connects,
     * Operate starts, input arrives or a view opens ("we're not on rig
     * network .. how are we using so much CPU?", 2026-12-17).
     *********************************************************************/
public:
    static constexpr int kTickMs = 20;
    static constexpr int kIdleTickMs = 200;
    /** Whether anything draws the output live now (the UI's: a rig view
     *  or the plot on screen). Unset: always, so nothing idles. Main
     *  thread. */
    static void setWatchedProbe(const std::function<bool()> &probe);
    /** The rule above, now. Main thread. */
    bool idleNow();
    /** The tick's interval now: kTickMs, or kIdleTickMs while idle */
    int tickIntervalMs() const { return m_tickTimer.interval(); }
    /** The rate right for now, at once (a mode change, a test) */
    void updateTickRate();

public slots:
    void slotInputValueChanged(quint32 universe, quint32 channel,
                               uchar value, const QString &key);

    /** Another audio input was chosen: on with that one. */
    void slotAudioCaptureRestarted();

    /** Audio spectrum from the shared AudioCapture → the "audio" data channel. */
    void slotAudioData(const QVector<double> &spectrumBands,
                       double maxMagnitude, quint32 power);

    /** Update a named real-time data channel (e.g. "joystick") injected into
     *  every subscribing effect script before each tick.  Call from the main thread. */
    void setDataChannel(const QString &name, const QVariantMap &data);
    /** The named data channel as effects get it next tick (empty if none). */
    QVariantMap dataChannel(const QString &name) const { return m_dataChannels.value(name); }

private slots:
    void slotTick();

    /** Stop the tick timer and destroy all EffectInstances early, before
     *  Qt's object-destruction cascade.  Connected to QCoreApplication::
     *  aboutToQuit; prevents a multi-second hang from QJSEngine teardown. */
    void slotPrepareQuit();

signals:
    /** A run that ends (Once, N times) ended this tick, its last frame out. */
    void runsEnded();
    /** failures() changed. */
    void failuresChanged();
    /** Effect @p paletteId's engine started (or came back from releasing). */
    void effectStarted(quint32 paletteId);
    /** It stopped (or began releasing): its overrides are gone. */
    void effectStopped(quint32 paletteId);
    /** An override was set or cleared on it. */
    void overridesChanged(quint32 paletteId);

private:
    /** @p leftOnly: a running scene started again -- only the effects whose
     *  wave there has just left (slotFunctionStartedAgain()). */
    void createInstancesForScene(quint32 sceneId, bool leftOnly = false);
    /** A follow spot's live Framing / Width on Subject onto its look. */
    void syncFollowSizesLive(EffectInstance *inst);
    /** An editor's preview plays @p inst, and no run does. */
    bool onlyPreviewed(const EffectInstance *inst) const;
    /** @a release false: an edit, not a scene leaving -- no release fade,
     *  so the old script is never picked up again by the create after.
     *  @a mayFinish: a wave set to finish (EffectInstance::finishesEarlyGo())
     *  may play its tail out. @a only: that instance alone. */
    void destroyInstancesForScene(quint32 sceneId, bool release = true, bool mayFinish = false,
                                  const EffectInstance *only = nullptr);

    /*********************************************************************
     * An early GO: a wave's tail finishes (QLCPalette::earlyGo())
     *********************************************************************/
    /** What becomes of the scenes a wave has left behind, each tick: let go
     *  of when the wave is done, when nothing took over (a Stop), or when
     *  what did puts another look on its heads. */
    void settleTails();
    /** Whether @p inst may play on in @p sceneId, which has left: a newer
     *  wave of its kind took over, or the new cue leaves its heads alone. */
    bool mayFinishIn(const EffectInstance *inst, quint32 sceneId) const;
    /** The newest engine of @p script after @p inst that plays any of
     *  @p fixtures now (not a tail); null: none. */
    const EffectInstance *newerWave(const EffectInstance *inst, const QSet<quint32> &fixtures) const;
    /** The engine a starting scene's effect @p paletteId would join: of
     *  several (a tail's look started again), one on its fixtures first. */
    EffectInstance *engineFor(quint32 paletteId, const Scene *scene) const;
    /** One effect palette, or one kind of wave and the tail before it, on
     *  the same channels: one write each -- the brighter level, and the
     *  newer wave's colour once it has reached the head. @p from: where each
     *  published instance's writes start in @p writes, in order. */
    static void joinTails(const QList<const EffectInstance *> &insts, const QList<int> &from,
                          QList<EffectInstance::DmxWrite> &writes, const Doc *doc);

    /** Collect every live instance's DMX writes into m_publishedWrites, which is
     *  the ONLY thing writeDMX() (MasterTimer thread) reads. Main thread only. */
    void publishWrites();
    /** setSizeMaster() */
    float m_sizeMaster = 1.0f;


    /** The RUNNING instance for @p paletteId, or nullptr. (Parked instances are
     *  deliberately not considered — they are held, not running.) */
    EffectInstance *instanceForPalette(quint32 paletteId) const;
    /** Drives the ticks by hand (instanceForPalette(), slotTick()); a
     *  friend, not a test-side `#define private public`. */
    friend class PixelBoxes_Test;
    friend class SteppedShow;
    friend class FireSpreadPerf_Test;

    /** Destroy the parked engine for @p paletteId, if any. */
    void discardParked(quint32 paletteId);

    Doc *m_doc;
    EffectScriptCache m_cache;
    /** hasOneShot(): whether a script runs once by itself, by its path. */
    mutable QHash<QString, bool> m_oneShotScripts;
    EffectPresetCache m_presetCache;

    /** Where the moving lights' beams are, for the effects that react to
     *  them (Catch): worked out once a tick, only when one asks. */
    StageBeams m_stageBeams;
    OutputTape m_tape;
    /** Whether the script at a path plays the tape, read once a path. */
    QHash<QString, bool> m_tapeScripts;
    bool playsTape(const QLCPalette *palette);
    /** Record while the show has an effect that plays the tape. */
    void lookForTape();
    int m_tapeTick = 0;
    /** What an effect that plays the tape needs before it ticks. */
    void handTape(EffectInstance *inst);

    QTimer m_tickTimer;
    static std::function<bool()> s_watchedProbe;
    /** Whether an output reaches a device, looked at twice a second */
    bool outputsLive();
    bool m_outputsLive = true;
    QElapsedTimer m_outputsCheckedAt;

    /**
     * m_instances is MAIN-THREAD ONLY. Every path that touches it — slotTick,
     * create/destroy, syncScene, slotPrepareQuit — runs on the GUI thread, and
     * writeDMX() deliberately does NOT: it reads m_publishedWrites instead.
     *
     * That separation is the whole point. writeDMX() used to take this mutex,
     * which meant the MasterTimer thread blocked for as long as slotTick held it
     * — and slotTick holds it across QJSEngine evaluation for every instance. Any
     * slow script, V4 GC pause or busy event loop was therefore transmitted
     * straight into DMX jitter, while MasterTimer also held m_dmxSourceListMutex.
     * The DMX thread must never wait on JavaScript.
     */
    mutable QMutex   m_instanceMutex;
    QList<EffectInstance*> m_instances;

    /** Round-robin cursor for periodic QJSEngine garbage collection: slotTick()
     *  GCs one instance every few ticks so effect-script heaps stay bounded over
     *  long shows (each runTick() allocates a fresh fixtures array). Spreading it
     *  one-per-tick avoids a synchronized GC burst across all instances. */
    int m_gcCursor = 0;
    int m_gcTick = 0;
    //!< Set when fresh input (midi/audio/joystick) arrives; lets slotTick wake
    //!< input-reactive effects that idled on an empty frame. Starts true so the
    //!< first tick after start always runs.
    bool m_inputDirty = true;

    /** Hand-off buffer: written by the main thread at the end of a tick, read by
     *  the MasterTimer thread in writeDMX(). Guarded by its own mutex, which is
     *  only ever held for a flat list copy — never across script evaluation. */
    mutable QMutex m_writesMutex;
    QList<EffectInstance::DmxWrite> m_publishedWrites;
    /** Show only: per published instance on a Show-only fixture, the
     *  gates and stamps (Function::previewGate(), showStamp()) of the
     *  scenes it plays for;
     *  a write's gateSet indexes it. All true: the write is not the show
     *  and goes out on the held fader (m_faders key | kHeldFader). */
    QVector<QVector<SceneGate> > m_publishedGateSets;
    /** What has drawn (hasDrawn()), published with the writes, under the
     *  same mutex: (scene id << 32) | effect palette id; a failed effect's
     *  palette id alone, with every bit of the scene half set. */
    QSet<quint64> m_drawn;
    /** setScenesOffStage(); main thread. */
    QSet<quint32> m_offStage;

    /**
     * Parked engines for palettes flagged QLCPalette::persistent(), keyed by
     * palette id.
     *
     * When the last scene using a persistent look stops, its instance is moved
     * here instead of being destroyed, and the next scene that uses THAT SAME
     * palette adopts it — engine, script state and phase intact — so a long
     * effect keeps its place across a scene change rather than restarting.
     * Parked instances are not ticked and write no DMX; they are simply held.
     *
     * Identity is the palette, which is the effect's identity: a different look
     * is a different effect and always starts clean. Main thread only.
     */
    QHash<quint32, EffectInstance*> m_parked;
    QHash<quint32, QString> m_failures;     ///< effect look -> why it would not start, or was stopped
    void noteFailure(quint32 effectPaletteId, const QString &why);

    bool m_registered = false;

    /** Named real-time data channels updated by external sources (joystick, beat…).
     *  Accessed only from the main thread; no mutex needed. */
    QHash<QString, QVariantMap> m_dataChannels;

    /** Live MIDI note state fed to the "midi" data channel for note-reactive
     *  effects (MIDI Keys/Flash/Puddles/Comet). Updated in slotInputValueChanged
     *  from the note/CC input channels the MIDI plugin decodes to. Main-thread. */
    struct MidiNoteState {
        uchar   velocity[128] = {0};   //!< last-struck velocity 0-127 (0 = never)
        bool    held[128]     = {false};
        bool    sustain       = false; //!< CC64
        int     lastNote      = -1;
        int     lastVelocity  = 0;
        quint32 noteOnCount   = 0;     //!< bumped on every fresh note-on
    };
    /** Note state per INPUT UNIVERSE, so an effect can pick which device (e.g. a
     *  band keyboard vs a Launchpad) it reacts to. data.midi exposes a merged
     *  "any" view plus data.midi.universes[<n>] per source. */
    QHash<quint32, MidiNoteState> m_midiByUniverse;
    /** m_midiByUniverse changed since the "midi" data channel was last
     *  published: slotTick() publishes it once (pb5). */
    bool m_midiDirty = false;
    /** Rebuild the "midi" data channel from m_midiState and publish it. */
    void publishMidiData();

    /** Start/stop the shared audio capture based on whether any live effect
     *  subscribes to the "audio" data channel. Called after instances change. */
    void updateAudioSubscription();
    static const int kAudioBands = 16;
    bool m_audioActive = false;   //!< audio capture registered+connected by us
    QWeakPointer<AudioCapture> m_audioCapture;   //!< the one, gone when the input is changed

    /** Per-universe GenericFaders used to write effect DMX through the fader
     *  pipeline instead of directly to preGMValues (which zeroIntensityChannels
     *  would wipe before processFaders re-writes colour faders). */
    /** The strobe channels written last tick: (universe << 9 | address) ->
     *  the value that stops the strobe (DmxWrite::steady) -- and what the
     *  tape has on a channel that keeps its value (a pan): where that was
     *  before. Used like
     *  m_faders: by writeDMX(), and once unregistered by what tears down. */
    QHash<int, uchar> m_strobing;
    /** Every channel of m_strobing not in @p still stops strobing, now. */
    void steadyStrobes(const QList<Universe*> &universes, const QHash<int, uchar> &still);
    QHash<int, QSharedPointer<GenericFader>> m_faders; // key = universe index (| kHeldFader)
    /** m_faders' key bit for a universe's held fader (Show only) */
    static constexpr int kHeldFader = 0x10000;
    /** The key's bits for the universe itself */
    static constexpr int kUniverseMask = 0xFFFF;
    /** The key's bits from here up: the override hit's place (DmxWrite::over),
     *  whose effects have faders of their own over the hit's values */
    static constexpr int kOverShift = 17;
    /** Places before they start again from 1 (what the key has room for) */
    static constexpr int kOverPlaces = 0x1FFF;
    /** The key's bit for a fader that plays the tape: over the effects' own */
    static constexpr int kTapeFader = 0x40000000;

    /** Give each effect played by an override hit (Universe::HitOverride) that
     *  hit's place, a later one for each hit fired. Main thread, under
     *  m_instanceMutex. */
    void placeOverHits();
    /** What @p inst, which plays the tape, writes: each as far in as it is. */
    QList<EffectInstance::DmxWrite> tapeWrites(const EffectInstance *inst) const;
    QHash<quint32, int> m_overPlaces;       ///< override hits on (function id) -> place
    int m_overPlace = 0;                    ///< the last place given

    /** Every scene @p inst plays is started by the show's hits and nothing else. */
    bool playsForHitsOnly(const EffectInstance *inst) const;
    QSet<quint32> m_hitFunctions;           ///< the hits' functions, as of the last effect started

    /** Last followspot beam position (pan/tilt degrees) per fixture, captured
     *  from the most recent Operate-mode tick.  Persists across scene
     *  transitions and instance teardown so a followspot effect configured for
     *  followMode = "lastPosition" resumes where the beam left off instead of
     *  jumping.  Main-thread only (written/read in slotTick). */
    QHash<quint32, QPointF> m_lastSpotDeg;
};

#endif // EFFECTSCRIPTRUNNER_H
