/*
  Q Light Controller Plus
  effectscript.h

  Loads a single effect .js file, validates it against the API contract,
  and provides callTick() to execute the script's tick() function.

  Script format (IIFE returning an effect object):

    (function() {
        var effect = new Object;
        effect.apiVersion = 1;
        effect.name        = "My Effect";
        effect.description  = "One-line description shown as combo tooltip";
        effect.notes        = "Longer paragraph shown in the effect editor panel";
        effect.fixtureTypes = ["moving", "rgb"];  // tags: moving, rgb, dimmer, shutter
        effect.author      = "Your name";

        // Input slots: normalized float values (0.0–1.0) fed by the host
        // from any input source (joystick axis, MIDI CC, OSC, …).
        // _time (seconds since start) is always injected by the host.
        effect.inputs = [
            { name: "x", description: "Pan axis",  defaultValue: 0.5 },
            { name: "y", description: "Tilt axis", defaultValue: 0.5 }
        ];

        // Named palette references the host resolves before each tick.
        // type matches a QLCPalette type string: "Color", "Dimmer", "PanTilt", etc.
        effect.palettes = [
            { name: "color",  type: "Color",  optional: true  },
            { name: "dimmer", type: "Dimmer", optional: true  }
        ];

        // Stage target references. The host pre-computes per-fixture aim angles
        // and injects them into each fixture descriptor as f.aimAt[name] = {pan, tilt}.
        effect.targets = [
            { name: "center", optional: true, description: "Aim center point" }
        ];

        // Parameters shown in the look editor.
        // When 'values' is present the param is an integer index shown as a dropdown.
        // When type is "path" the param is an XY drawn-path widget; min/max/defaultValue
        // are ignored and the value is stored as a JSON array [[x,y], ...] of 0-1 pairs.
        effect.parameters = [
            { name: "speed", description: "Scale", min: 0.1, max: 3.0, defaultValue: 1.0 },
            { name: "mode",  description: "Mode",  min: 0,   max: 2,   defaultValue: 0,
              values: ["Alternate", "Gradient", "Spread"] },
            { name: "path",  description: "Movement path", type: "path" }
        ];

        // Called every ~50 Hz tick while the scene is running.
        //   fixtures  – array of FixtureDescriptor objects (see below)
        //   inputs    – { slotName: 0.0-1.0, …,
        //                 _time:      seconds since scene start,
        //                 _beat:      0.0-1.0 sawtooth phase within current beat,
        //                 _bpm:       current BPM (0 = no beat source),
        //                 _beatCount: integer count of beats since start }
        //   palettes  – { paletteName: resolvedValues | null, … }
        //   params    – { paramName: value, … }
        //   state     – persistent plain object (reset on scene start)
        //
        // Returns an array (one entry per fixture, same order as fixtures[]).
        // Each entry is a plain object with any of:
        //   pan, tilt (degrees), dimmer (0-1),
        //   r, g, b, w, a, uv (0-255), gobo (index), shutter (0-1)
        // Omit fields the script doesn't control.
        effect.tick = function(fixtures, inputs, palettes, params, state) {
            return fixtures.map(function(f) {
                // f.aimAt.center = { pan: degrees, tilt: degrees }  (when target bound)
                return { pan: inputs.x * f.panRange, tilt: inputs.y * f.tiltRange };
            });
        };

        return effect;
    })()

  FixtureDescriptor fields available inside tick():
    id         – quint32 fixture id
    head       – head index (0 for single-head)
    panRange   – degrees (from QLCPhysical, default 360)
    tiltRange  – degrees (from QLCPhysical, default 270)
    hasPanTilt – bool
    hasRGB     – bool
    hasDimmer  – bool
    hasGobo    – bool
    hasShutter – bool
    pos        – { x, y, z } in metres (rig 3D world position, or {0,0,0})
    aimAt      – { <targetName>: { pan: deg, tilt: deg }, … }
                 pre-computed aim angles for each bound effect.targets entry

  Licensed under the Apache License, Version 2.0 (the "License");
*/

#ifndef EFFECTSCRIPT_H
#define EFFECTSCRIPT_H

#include <QJSEngine>
#include <QJSValue>
#include <QString>
#include <QCoreApplication>
#include <functional>
#include <QList>
#include <QStringList>

#include "spreadlayer.h"

class EffectScript
{
public:
    EffectScript();

    /** Load and evaluate @p path. Returns true iff the script is valid.
     *
     *  A script can share helpers with others: @c effect.requires = ["wled"]
     *  evaluates lib/wled.js (beside the script, else in the system scripts
     *  directory's lib/) first, into the same engine -- what a family of ports
     *  of one source's effects needs, rather than a copy in each. */
    bool load(const QString &path);

    bool isValid() const { return m_valid; }
    /** Why load() failed, in a few words ("its script has an error: ..."). */
    QString lastError() const { return m_error; }
    QString filePath() const { return m_filePath; }

    // --- Metadata (available after a successful load()) ---
    QString     name()         const { return m_name; }
    QString     description()  const { return m_description; }
    QString     notes()        const { return m_notes; }
    QString     author()       const { return m_author; }
    /** The WLED effect this is a port of, by WLED's own name ("Chase") --
     *  empty for a native effect. A WLED lantern set to that effect is drawn
     *  by running this on its LEDs (the rig view's LanternPixels). */
    QString     wled()         const { return m_wled; }
    /** The newest script API this app has. A script says which it was written
     *  for (effect.apiVersion); one that says more is refused, with the
     *  reason, where it would have run without what it asks for: no light,
     *  and no word. Raise it in the release that adds to the API
     *  (docs/dev/EFFECTSCRIPT_API.md, "API versions"): 1 is 0.6 and before,
     *  2 is 0.7, 3 is 0.8. */
    static constexpr int ApiVersion = 3;
    int         apiVersion()   const { return m_apiVersion; }
    /** Generator content version (effect.version; default 1). Bumped by the
     *  author when params/behaviour change; used to reason about Effects
     *  (presets) authored against an older Generator. */
    int         version()      const { return m_version; }

    // --- Lifecycle (see docs/design/EFFECT_LIFECYCLE_DESIGN.md) ---
    /** "loop" (default) | "reactive" | "oneshot". */
    QString     lifecycle()    const { return m_lifecycle; }
    bool        isOneShot()    const { return m_lifecycle == QLatin1String("oneshot"); }
    /** One-shot sync target: "entrance" | "span" | "exit". */
    QString     syncTo()       const { return m_syncTo; }
    /** One-shot end behaviour: "hold" | "release". */
    QString     onFinish()     const { return m_onFinish; }
    /** Fallback one-shot length (ms) when nothing else resolves it. */
    int         naturalDurationMs() const { return m_naturalDurationMs; }
    /** A wave: the param that sets its cycles per second (per beat on a
     *  speed master), declared as `effect.cycleParam = "rate"`; "" when it
     *  names none. Run Once or N times, such an effect plays whole cycles
     *  and ends where its wave does (EffectInstance), and the Look Editor
     *  offers one cycle's Length for it. */
    QString     cycleParam()   const { return m_cycleParam; }
    /** It plays in steps, each whole in itself (a zip, a flash): declared as
     *  `effect.runSteps = { rate: "speed", timing: "timing",
     *  division: "division", perBeat: [...] }`. Run Once or N times with its
     *  Length on auto, it plays that many steps from its start and ends
     *  (EffectInstance), whatever the cue's time is. */
    struct RunSteps
    {
        QString rate;               ///< the param: steps a second (per beat on a speed master)
        QString timing;             ///< the param that is 0 on the beat; empty: never on it
        QString division;           ///< the param that picks from perBeat
        QList<double> perBeat;      ///< steps a beat, by division
        bool isValid() const { return !rate.isEmpty(); }
    };
    const RunSteps &runSteps() const { return m_runSteps; }

    /** It takes the host's spread (SpreadLayer): reads fixture.phase when
     *  inputs._spread is on. Declared as `effect.hostSpread = "spread,reverse"`,
     *  naming its own params the host spread stands in for (comma-separated;
     *  "" when it has none). */
    bool        takesHostSpread() const { return m_takesHostSpread; }
    /** Which head of that spread it plays first, so the Look Editor can name
     *  the way its wave runs: "last" (the default: it adds fixture.phase to
     *  its time, so the largest is ahead), "first" (it takes it off) or
     *  "none" (the phase is a place, not a moment). Declared as
     *  `effect.spreadLeads = "first"`. */
    SpreadLayer::Leads spreadLeads() const { return m_spreadLeads; }

    /** It spreads out from a point: each head gets "fromTarget", how far it
     *  stands (metres, on the floor) from the look's Aim target, centre
     *  stage without one -- each pixel of a pixel fixture by its own place
     *  -- and the inputs "_fromTargetFar" (the farthest head's) and
     *  "_targetAimed". Declared as `effect.targetDistance = true`. */
    bool        wantsTargetDistance() const { return m_wantsTargetDistance; }
    /** It spreads out from a point it measures from itself (Ring): the
     *  inputs "_startX" and "_startY" are where that is now (metres, as
     *  floorX and floorY), each tick, and "_targetAimed" as above. Declared
     *  as `effect.startPoint = true`. */
    bool        wantsStartPoint() const { return m_wantsStartPoint; }
    /** Either: the layer page offers where it starts from. */
    bool        startsFromPoint() const { return m_wantsTargetDistance || m_wantsStartPoint; }
    /** What its first and second colours are, for the layer page's two
     *  colour buttons (Ring's "Ring" and "Tail"); empty: no buttons.
     *  Declared as `effect.colourNames = ["Ring", "Tail"]`. */
    QStringList colourNames() const { return m_colourNames; }
    /** It sweeps in from a side of the stage: each head gets "floorX" and
     *  "floorY", where it stands on the floor (metres; +X stage left, +Y
     *  downstage) -- each pixel of a pixel fixture by its own place -- and
     *  the input "_floorBox" {x0, y0, x1, y1}, the heads' extent. Worked
     *  out with the target distances, only when the heads or where they
     *  stand change. Declared as `effect.floorPlace = true`. */
    bool        wantsFloorPlace() const { return m_wantsFloorPlace; }
    /** While the param it names is on, each head gets "mirrorOf": the index
     *  of the head standing in its place across the target's line up- and
     *  downstage (MirrorPairs), -1 without one. Worked out with the target
     *  distances. Declared as `effect.mirrorPairs = "edgeMatch"`; empty when
     *  it wants none. */
    QString     mirrorPairsParam() const { return m_mirrorPairsParam; }
    /** It brings up the floor lights under the look's Aim target (the
     *  follow spot's subject, FloorFollow): lights that cannot point, in or
     *  on what people walk on, join it as the fixture type "floor", and
     *  each such cell gets "floorLevel", 0..1, by the look's floorLights
     *  and floorRadius -- worked out again when the subject or the heads
     *  move. Declared as `effect.floorFollow = true`. */
    bool        wantsFloorFollow() const { return m_wantsFloorFollow; }
    /** It reacts to where moving lights' beams, or a person, are (the Catch
     *  effects, LightCatch): it runs on lights that cannot point (the
     *  fixture type "fixed"), and each tick gets what each head has caught
     *  as "_caught", by the look's catches and reach. Declared as
     *  `effect.catches = true`. */
    bool        wantsCaught() const { return m_wantsCaught; }
    /** It plays the show's last seconds back (Rewind, OutputTape): it runs
     *  on what a tape may have (the fixture type "tape"), each head gets
     *  "followSpot" (a follow spot is pointing it now), and it answers with
     *  "tape" (as it was that many seconds before the run began) or "echo"
     *  and "echoEvery". Declared as `effect.tape = true`. */
    bool        wantsTape() const { return m_wantsTape; }
    /** One run of it is as long as param @c of seconds, played at param
     *  @c speed's rate, unless the look sets a Length: declared as
     *  `effect.runTime = { of: "back", speed: "speed" }` (one-shots). */
    struct RunTime
    {
        QString of;
        QString speed;
        bool isValid() const { return !of.isEmpty(); }
    };
    const RunTime &runTime() const { return m_runTime; }
    /** It reads the cue's time as "_cueTime" (seconds): the look's Length,
     *  else the chase step or Show Tree cue it plays in, else its
     *  naturalDurationMs -- what a one-shot's run length is. Declared as
     *  `effect.cueTime = true`. */
    bool        wantsCueTime() const { return m_wantsCueTime; }
    /** It plays the look's colour palettes themselves (Palette Steps): each
     *  head gets "look", the look's colours as that head shows them as a
     *  layer's Colour (its white, amber and UV, a gel by its own emitters),
     *  and what it answers is the head's colour, black included. Declared as
     *  `effect.playsPalettes = true`. */
    bool        playsPalettes() const { return m_playsPalettes; }
    /** A run of Once (At the end: Hold) with its Length on auto ends when the script says it
     *  is done (state.done), not at the cue's time: Fire Spread ends when
     *  the fire has reached every head, and holds (At the end: Hold) as it
     *  stands then. A set Length, or N times, still ends on time. Declared
     *  as `effect.endsWhenDone = true`. */
    bool        endsWhenDone() const { return m_endsWhenDone; }
    QStringList hostSpreadParams() const
    {
        QStringList out;
        foreach (const QString &p, m_hostSpreadParam.split(QLatin1Char(','), Qt::SkipEmptyParts))
            out << p.trimmed();
        return out;
    }

    /** Fixture-type tags declared in the script (e.g. "moving", "rgb", "dimmer").
     *  Empty list means the script works with any fixture type. */
    QStringList fixtureTypes() const { return m_fixtureTypes; }

    struct InputDef {
        QString name, description;
        float defaultValue = 0.5f;
    };
    struct PaletteDef {
        QString name, description, type; // type: "Color", "Dimmer", "PanTilt", …
        bool optional = true;
    };
    struct TargetDef {
        QString name, description;
        bool optional = true;
    };
    struct ParamDef {
        QString name, description;
        QString label;          // optional short name for a row or form (<= ~32 chars);
                                // description stays the long explanation (tooltip)
        QString type;           // "" or "path" (XY drawn path) or "text" (words to show)
                                // or "image" (a picture kept in the show: MatrixImage);
                                // "path", "text" and "image" params ignore min/max
        float min = 0.0f, max = 1.0f, defaultValue = 0.5f;
        QString defaultText;    // a "text" param's defaultValue
        QString unit;           // "cm": a length, kept in centimetres and shown and
                                // typed in the unit Settings -> Units picks
        QStringList enumValues; // non-empty → render as dropdown; value is integer index
        QStringList aliases;    // former names; stored values under an alias map to this param
        double warnAbove = 0.0; // over this (when > 0) the value is shown with @warning
        QString warning;
        /** What to say beside @p value (a rate: how many a second,
         *  SpeedMasters::perSecond()): @warning over @warnAbove, else empty. */
        QString warningFor(double value) const
        { return warnAbove > 0.0 && value > warnAbove + 1e-6 ? warning : QString(); }

        /** activeWhen: the row only counts while another param has (or
         *  hasn't) one of these values -- the follow spot's Width on Subject
         *  only with Framing: Custom. An editor greys it otherwise and says
         *  why (inactiveReason()). Every condition must hold. */
        struct Condition
        {
            QString param;
            QList<double> is;       ///< it has one of these...
            QList<double> notIn;    ///< ...or none of these
        };
        QList<Condition> activeWhen;

        /** `tune: true`: a Tune it setting (the 0.7 depth plan, UX-86),
         *  kept under the layer page's More Effect Settings fold until the
         *  person opens it (open as built at Advanced). */
        bool tune = false;

        /** What a person reads for this parameter: a name, never a sentence or
         *  an identifier. The script's own `label`; else the description up to a
         *  "(", " -- " or ":" when that is short; else the name, "panRate" ->
         *  "Pan Rate". The whole description is the tooltip. */
        QString displayLabel() const;
        static constexpr int maxLabelLength = 32;
    };

    /** Why @p def (one of @p defs) doesn't count with these @p values (each param's value,
     *  its default where @p values has none): "Set by Framing: Waist Up",
     *  "Not used with Framing: Custom", "Set by Width on Subject: 4'". Empty:
     *  it counts. @p valueText says a value as the UI shows it (a "cm"
     *  param in Settings > Units, an enum by its label). */
    template <typename Map>
    static QString inactiveReason(const QList<ParamDef> &defs, const ParamDef &def, const Map &values,
                                  const std::function<QString(const ParamDef &, double)> &valueText)
    {
        for (const ParamDef::Condition &c : def.activeWhen)
        {
            const ParamDef *by = nullptr;
            for (const ParamDef &d : defs)
                if (d.name == c.param)
                    by = &d;
            if (by == nullptr)
                continue;
            const double v = values.value(c.param, double(by->defaultValue));
            auto has = [v](const QList<double> &list) {
                for (double x : list)
                    if (qAbs(x - v) < 1e-6)
                        return true;
                return false;
            };
            if (!c.is.isEmpty() && !has(c.is))
                return QCoreApplication::translate("EffectScript", "Set by %1: %2")
                       .arg(by->displayLabel(), valueText(*by, v));
            if (has(c.notIn))
                return QCoreApplication::translate("EffectScript", "Not used with %1: %2")
                       .arg(by->displayLabel(), valueText(*by, v));
        }
        return QString();
    }

    QList<InputDef>   inputDefs()       const { return m_inputs;          }
    QList<PaletteDef> paletteDefs()    const { return m_palettes;        }
    QList<TargetDef>  targetDefs()     const { return m_targets;         }
    QList<ParamDef>   paramDefs()      const { return m_params;          }
    /** Named real-time data channels this script subscribes to (e.g. "joystick"). */
    QStringList       dataChannelKeys() const { return m_dataChannelKeys; }

    /** Call tick(fixtures, inputs, palettes, params, state, data).
     *  Must be called from the thread that created this EffectScript.
     *  @p state is an in/out persistent JS object (survives between ticks).
     *  @p data is an object keyed by channel name (e.g. data.joystick.pan).
     *  Returns the raw QJSValue returned by the script (array of intents),
     *  or an invalid QJSValue on error. */
    QJSValue callTick(const QJSValue &fixtures,
                      const QJSValue &inputs,
                      const QJSValue &palettes,
                      const QJSValue &params,
                      QJSValue       &state,
                      const QJSValue &data,
                      bool            packedAnswers = false);

    /** Create a fresh empty state object in this engine. */
    QJSValue newState();

    /** The error its tick() ends in, frame after frame, so it plays nothing:
     *  empty while it answers (one bad frame is not said) */
    QString tickError() const { return m_threw >= 10 ? m_tickError : QString(); }

    /** Access the engine (e.g. to build JS arg objects). */
    QJSEngine *engine() const { return const_cast<QJSEngine*>(&m_engine); }

private:
    /** load(), but for the watch on its time (ScriptWatch) */
    bool read(const QString &path);
    /** It never came to an end: said, and not run again till its file changes */
    void neverEnds(const QString &why);
    bool parseMeta();

    /** Wrap a QLC+ RGBScript (rgbMap/rgbMapStepCount API) as an effect: parse its
     *  `properties` into params, seed Math.random for reproducibility, and install
     *  a host tick() that maps its per-cell output onto the fixtures via the grid.
     *  Called from load() when the script exposes rgbMap() but no tick(). */
    bool loadRGBScript();

    QJSEngine m_engine;
    QJSValue  m_script;   // the object returned by the IIFE
    QJSValue  m_tickFn;   // the tick() function ref
    QString   m_tickError;          //!< what tick() last threw
    int       m_threw = 0;          //!< how many times running
    int       m_errorsSaid = 0;     //!< in the log
    int       m_packedSaid = -1;  //!< what __packedAnswers was last set to (-1: never)

    QString     m_filePath;
    QString     m_name, m_description, m_notes, m_author, m_wled;
    int         m_apiVersion = 0;
    int         m_version = 1;
    QString     m_lifecycle = QStringLiteral("loop");
    QString     m_syncTo    = QStringLiteral("span");
    QString     m_onFinish  = QStringLiteral("hold");
    int         m_naturalDurationMs = 2000;
    QString     m_cycleParam;
    RunSteps    m_runSteps;
    bool        m_takesHostSpread = false;
    SpreadLayer::Leads m_spreadLeads = SpreadLayer::LargestPhase;
    bool        m_wantsTargetDistance = false;
    bool        m_wantsStartPoint = false;
    QStringList m_colourNames;
    bool        m_wantsFloorPlace = false;
    QString     m_mirrorPairsParam;
    bool        m_wantsFloorFollow = false;
    bool        m_wantsCaught = false;
    bool        m_wantsTape = false;
    RunTime     m_runTime;
    bool        m_wantsCueTime = false;
    bool        m_playsPalettes = false;
    bool        m_endsWhenDone = false;
    QString     m_hostSpreadParam;
    QStringList m_fixtureTypes;

    QList<InputDef>   m_inputs;
    QList<PaletteDef> m_palettes;
    QList<TargetDef>  m_targets;
    QList<ParamDef>   m_params;
    QStringList       m_dataChannelKeys;

    bool m_valid = false;
    QString m_error;
};

#endif // EFFECTSCRIPT_H
