/*
  QLC+ Effect Script: Followspot
  Move a set of fixtures using two joystick axes (pan/tilt).
  Compatible with any gamepad or MIDI controller mapped to the x/y inputs.

  Velocity-based: the stick deflects a setpoint at a rate proportional to
  deflection.  Releasing the stick holds the current position, so the beam
  stays put without continuous pressure.  Setpoint is initialized from the
  Aim target when one is bound (followTarget slot), allowing smooth handoff
  from a pre-set scene Aim palette position.
*/
(function() {
    var effect = new Object;
    effect.apiVersion  = 1;
    effect.name        = "Followspot";
    effect.description = "Pan/tilt fixtures with joystick X/Y axes";
    effect.author      = "QLC+";
    // "floor": the lights in the floor under the subject (the host's
    // FloorFollow) join it while Floor Lights is on; any other light that
    // cannot point is left out, as it always was.
    effect.fixtureTypes = ["moving", "floor"];
    // Each floor cell gets fixture.floorLevel, 0..1: how far up it comes
    // for where the subject stands (Floor Lights, Floor Radius).
    effect.floorFollow = true;
    effect.notes = "Maps joystick X/Y axes to pan and tilt so you can fly moving heads live. This effect controls POSITION — it never touches colour, and it touches the dimmer only when Fade Near Limit or Fade When Blocked is set, so the scene's own Color/Dimmer palettes otherwise retain control. Fade Near Limit dims a head as the target nears the edge of what it can point at, reaching dark where it cannot follow, so it goes out rather than sticking lit at its limit. Fade When Blocked takes a head out, over that many milliseconds, while something solid on stage -- a closed drape, a wall, a riser, a tower -- stands between it and the subject, and brings it back once the way is clear. Framing sizes the beam from the followed Person's Height -- Head & Shoulders, Waist Up or Full Body -- and keeps the top of the beam just over their head; Framing Size makes it looser or tighter; Custom uses the Width On Subject, which zooms each head that has a zoom so its beam is that wide where it lands on the subject, whatever the throw -- a near head zooms out, a far one in -- within the lens's range. D-pad Left and Right close and open the beam while it plays (the Framing Size, the Width on Subject, or the beam angle when no size is set); Save Positions keeps it. Top Speed is how fast the subject moves on the stage with the left stick at full throw (a brisk walk by default); the right stick moves it finer (Fine Stick, a share of Top Speed) and the two add; Response Curve makes the stick fine near the centre; D-pad Up and Down step the speed (x0.25 to x2) while it plays. Deadzone is the controller's (HID device profile). Person Height biases the tilt centre so the beam lands at the subject's head. Bind the followTarget slot to a stage target to seed the initial position from a pre-set Aim palette. Floor Lights brings up the lights in the floor under the subject as they walk -- LED bars in the steps, uplights on the deck: any light that cannot point and sits in or on what people walk on, put in this look. Within Radius lights every floor light (each cell of a bar on its own) near the subject, full within the Floor Radius and out at twice it; Off leaves them to the scene. Floor Fade is how long a floor light takes to come up or go down. Leaves a Trail keeps the floor lights they have walked over up behind them: Fades lets each one go out over the Trail Time, Stays keeps them until the cue ends, so they paint the steps as they walk. It scales what the scene gives those lights, so their colour and level stay the scene's.";

    // The host injects joystick data automatically when a HID profile is active.
    // Manual input bindings (x / y) are kept as a fallback for non-HID controllers.
    effect.dataChannels = ["joystick"];

    effect.inputs = [
        { name: "x", description: "Pan axis fallback (0=left, 0.5=center, 1=right)", defaultValue: 0.5 },
        { name: "y", description: "Tilt axis fallback (0=up, 0.5=center, 1=down)",   defaultValue: 0.5 }
    ];

    // Position-only effect: no colour or dimmer palettes. The scene's own
    // Color/Dimmer palettes are left untouched so movement composes on top of
    // whatever look is active.
    effect.palettes = [];

    // No target binding: the followspot reads its target IMPLICITLY from the
    // scene's own Aim look.  The host injects that as fixture.sceneTarget and,
    // when present, moves the shared aim point so the heads converge — this
    // effect then defers (emits no pan/tilt).  Free-fly (no Aim look) is the
    // only case this script flies angles itself.

    // Sensitivity and deadzone are deliberately NOT effect parameters — they are
    // global joystick settings (HID device profile / I/O Manager) and arrive via
    // the joystick data channel. Only the followspot-specific person-height bias
    // and the scene-transition seeding mode are configured here.
    //
    // followMode controls where the subject is when this effect starts on it,
    // unless the cue itself puts the subject somewhere: then it is there
    // (Blocking::startCue()).
    //   "lastPosition" (default) — where a follow spot last had that subject;
    //       where the show has it when none did yet.
    //   "snapToTarget" — where the show has it, every time.
    // Free-fly (no Aim look): "lastPosition" resumes from where each head's
    // own beam was left, else its physical centre.
    effect.parameters = [
        { name: "followMode",   label: "Follow Mode", description: "Where the subject is when a follow spot starts on them and the cue doesn't move them: where one last had them, or where the show has them", values: ["lastPosition", "snapToTarget"], valueLabels: ["Hold Last Position", "Snap to Target"], defaultValue: 0 },
        { name: "personHeight", label: "Person Height", description: "Height of the person being followed (free-fly only) -- adjusts the tilt centre", unit: "cm", min: 50, max: 250, defaultValue: 170 },
        { name: "fadeNearLimit", label: "Fade Near Limit", description: "Fade a head out over this many degrees before its pan/tilt limit, dark where it cannot reach the target (0 = off)", min: 0, max: 45, defaultValue: 0 },
        { name: "fadeWhenBlocked", label: "Fade When Blocked", description: "Fade a head out over this many milliseconds while a drape, wall, riser or tower stands between it and the subject, back when clear (0 = off)", min: 0, max: 5000, defaultValue: 0 },
        // Framing: how much of the person the beam takes, sized from the
        // followed Person's Height, each head from its own throw and lens
        // (the host's FollowSpotFraming). Custom is the Width on Subject.
        { name: "framing", label: "Framing", description: "How much of the followed person the beam takes, from their Height: head and shoulders, waist up, the full body, or Custom (the Width on Subject)", values: ["custom", "headShoulders", "waistUp", "fullBody"], valueLabels: ["Custom", "Head & Shoulders", "Waist Up", "Full Body"], defaultValue: 0 },
        { name: "framingSize", label: "Framing Size", description: "The Framing a little looser or tighter: 100% as it is, 110% a tenth wider. D-pad Left and Right step it while the follow spot plays; Save Positions keeps it", unit: "%", min: 25, max: 300, defaultValue: 100, activeWhen: [{ param: "framing", not: [0] }] },
        { name: "sizeOnSubject", label: "Width on Subject", description: "Custom: zoom each head so its beam is this wide on the subject, whatever its distance (0 = off). D-pad Left and Right step it while the follow spot plays", unit: "cm", min: 0, max: 800, defaultValue: 0, activeWhen: [{ param: "framing", is: [0] }] },
        { name: "beamAngle", label: "Beam Angle", description: "With no size on the subject: the beam angle every head zooms to, in degrees (0 = the scene's own zoom). D-pad Left and Right step it while the follow spot plays", unit: "°", min: 0, max: 90, defaultValue: 0, activeWhen: [{ param: "framing", is: [0] }, { param: "sizeOnSubject", is: [0] }] },
        // The feel (the host moves the subject with these; free-fly below too).
        // A speed is kept in cm a second and shown in Settings > Units.
        { name: "topSpeed", description: "Top Speed (how fast the subject moves on the stage with the left stick at full throw: a brisk walk is the default)", unit: "cm/s", min: 15, max: 600, defaultValue: 182.88 },
        { name: "fineStick", description: "Fine Stick (the right stick's full throw, as a percentage of Top Speed: for small corrections)", unit: "%", min: 5, max: 100, defaultValue: 20 },
        // Floor follow: the lights in the floor under the subject. A
        // length is kept in cm and shown in Settings > Units.
        { name: "floorLights", label: "Floor Lights", description: "Bring up the lights in the floor under the subject as they walk (step bars, uplights): every one within the radius, or none", values: ["off", "withinRadius"], valueLabels: ["Off", "Within Radius"], defaultValue: 0 },
        { name: "floorRadius", label: "Floor Radius", description: "How near the subject a floor light comes up full: it fades out by twice this distance", unit: "cm", min: 5, max: 600, defaultValue: 45.72, activeWhen: [{ param: "floorLights", not: [0] }] },
        { name: "floorFade", label: "Floor Fade", description: "How long a floor light takes to come up or go down as the subject walks, in milliseconds (0 = at once)", min: 0, max: 5000, defaultValue: 300, activeWhen: [{ param: "floorLights", not: [0] }] },
        // The trail: what a floor light does once the subject has walked on.
        { name: "floorTrail", label: "Leaves a Trail", description: "What the floor lights do once the subject has walked on: go down (Off), fade out behind them over the Trail Time, or stay up until the cue ends", values: ["off", "fades", "stays"], valueLabels: ["Off", "Fades", "Stays"], defaultValue: 0, activeWhen: [{ param: "floorLights", not: [0] }] },
        { name: "trailTime", label: "Trail Time", description: "How long a floor light takes to go out behind the subject, in seconds", unit: "s", min: 0.5, max: 60, defaultValue: 4, activeWhen: [{ param: "floorLights", not: [0] }, { param: "floorTrail", is: [1] }] },
        { name: "responseCurve", description: "Response Curve (0 = speed follows the stick evenly; higher = fine near the centre, Top Speed only at full throw)", unit: "%", min: 0, max: 100, defaultValue: 40 }
    ];

    effect.tick = function(fixtures, inputs, palettes, params, state, data) {
        // Prefer automatic joystick data channel (HID profile active) over
        // manual input bindings — fall back to inputs.x/y for other controllers.
        var joystick = data && data.joystick;
        var rawX  = joystick ? joystick.pan  : (inputs.x !== undefined ? inputs.x  : 0.5);
        var rawY  = joystick ? joystick.tilt : (inputs.y !== undefined ? inputs.y  : 0.5);

        // sensitivity / deadzone are GLOBAL joystick settings, supplied by the
        // host through the joystick data channel (HID profile / I/O Manager).
        // Fall back to conservative defaults when no joystick channel is active.
        var dz  = (joystick && joystick.deadzone    !== undefined) ? joystick.deadzone    : 0.05;
        var sen = (joystick && joystick.sensitivity !== undefined) ? joystick.sensitivity : 1.0;
        var pH  = params.personHeight !== undefined ? params.personHeight : 170;

        // Tilt bias: 170 cm is neutral; person height shifts the setpoint at init.
        // Applied once at initialization rather than every tick.
        var tiltBias = (170 - pH) / 300 * 0.12;  // fraction of tilt range

        // Velocity from stick position: 0 at centre/deadzone, ±1 at extremes
        // (the fallback, for a controller the host does not drive).
        function axisVelocity(v) {
            var delta = v - 0.5;
            if (Math.abs(delta) < dz) return 0.0;
            var sign  = delta > 0 ? 1 : -1;
            var scale = (Math.abs(delta) - dz) / (0.5 - dz);
            return sign * scale;
        }

        var xVel = axisVelocity(rawX);
        var yVel = axisVelocity(rawY);

        // The time this tick really took (seconds), not an assumed 20 ms: a
        // late tick moves as far as the stick was held for. Capped, so a
        // stall is not one big jump.
        var now = inputs._time;
        var dt = 0.02;
        if (now !== undefined && state.lastTime !== undefined)
            dt = Math.max(0, Math.min(0.1, now - state.lastTime));
        if (now !== undefined)
            state.lastTime = now;

        // The host's follow spot motion: how fast to go on the stage, in
        // metres a second (Top Speed, the speed step, the response curve and
        // the fine stick in it, eased in and out). Free-fly turns it into
        // pan and tilt below.
        var hostVel = joystick && joystick.vx !== undefined;
        var vx = hostVel ? joystick.vx : 0;
        var vy = hostVel ? joystick.vy : 0;
        var centre = hostVel && joystick.cx !== undefined
                     ? { x: joystick.cx, y: joystick.cy, z: joystick.cz } : { x: 0, y: 0, z: 0 };

        // With no size on the subject: the beam angle (the look's, or the
        // pad's for this run -- the host hands it over as beamAngle).
        var angle = params.beamAngle !== undefined ? params.beamAngle : 0;

        // A beam angle on this head's lens, 0..1 of its zoom.
        function zoomFor(f, deg) {
            var span = f.lensMax - f.lensMin;
            return Math.min(1, Math.max(0, (deg - f.lensMin) / span));
        }

        // Shortest-path / no-wipe between scenes is handled host-side in the
        // target case (the aim point moves in floor space, a straight line);
        // free-fly below simply integrates the stick from centre.

        // Floor lights: each floor cell eases toward the level the host
        // gives it (fixture.floorLevel) over Floor Fade, kept per cell.
        var floorOn = params.floorLights !== undefined && params.floorLights > 0;
        var floorFade = params.floorFade !== undefined ? params.floorFade : 300;
        // The trail (Leaves a Trail): how far each cell has been walked
        // over, kept as the subject goes on -- all of it (Stays), or down
        // over the Trail Time (Fades). A run starts with a clean floor.
        var trail = floorOn && params.floorTrail !== undefined ? Math.round(params.floorTrail) : 0;
        var trailTime = params.trailTime > 0 ? params.trailTime : 4;
        function floorIntent(f) {
            var cell = f.id + "_" + (f.head !== undefined ? f.head : -1);
            var key = "floor_" + cell, trailKey = "trail_" + cell;
            if (!floorOn || f.floorLevel === undefined) {
                delete state[key];
                delete state[trailKey];
                return {};
            }
            var want = Math.max(0, Math.min(1, f.floorLevel));
            var lv = state[key] !== undefined ? state[key] : want;
            if (trail > 0) {
                // Switched on while it plays: from where the light is.
                var left = state[trailKey] !== undefined ? state[trailKey] : lv;
                if (trail === 1)
                    left -= dt / trailTime;
                want = state[trailKey] = Math.max(want, left);
            } else if (state[trailKey] !== undefined) {
                delete state[trailKey];
            }
            if (trail > 0 && lv > want) {
                // On its way out: at the trail's own pace, not Floor Fade's.
                lv = want;
            } else if (floorFade > 0) {
                var stepBy = dt * 1000 / floorFade;
                lv = lv < want ? Math.min(want, lv + stepBy) : Math.max(want, lv - stepBy);
            } else {
                lv = want;
            }
            state[key] = lv;
            // All the way up: nothing written, the scene's own level.
            if (lv >= 1)
                return {};
            // A bar's cell by its own level (its dimmer, if any, is the
            // whole bar's); a one-cell light by its dimmer.
            return f.heads > 1 ? { level: lv } : { dimmer: lv };
        }

        return fixtures.map(function(f) {
            if (!f.hasPanTilt)
                return floorIntent(f);
            var intent = {};

            if (f.hasPanTilt) {
                // TARGET MODE: when the scene has an aim target, the host moves the
                // shared aim point with the joystick and the scene's Aim look
                // re-aims EVERY head at it, so multiple heads stay converged on the
                // spot (per-fixture angle flying can't do that — equal angle steps
                // from different geometries diverge).  Emit no pan/tilt here so this
                // effect doesn't fight the Aim look; it just declares the scene a
                // followspot and carries followMode / personHeight.
                var hasTarget = f.sceneTarget && f.sceneTarget.pan !== undefined;
                if (hasTarget) {
                    // Fade near the limit: the head is about to stick where it
                    // can go no further, so take its light down with the
                    // margin it has left, dark once it cannot reach. Only the
                    // dimmer, and only while fading -- a tick that writes no
                    // dimmer hands the channel straight back to the scene.
                    var fade = params.fadeNearLimit !== undefined ? params.fadeNearLimit : 0;
                    var margin = f.sceneTarget.reachMargin;
                    var level = 1;
                    if (fade > 0 && margin !== undefined && margin < fade)
                        level = Math.max(0, margin / fade);

                    // Fade when blocked: something solid on stage between
                    // the head and the subject (the host's line of sight,
                    // f.sceneTarget.blocked). Ramp out over the set time
                    // while blocked and back up once clear; same hand-back
                    // as above -- no dimmer once it is all the way up.
                    var blockFade = params.fadeWhenBlocked !== undefined ? params.fadeWhenBlocked : 0;
                    var seenKey = "seen_" + f.id;
                    if (blockFade > 0 && f.sceneTarget.blocked !== undefined) {
                        var seen = state[seenKey] !== undefined ? state[seenKey] : 1;
                        // A tick's worth of the fade (a 50 Hz tick, as it always was).
                        var step = 20 / blockFade;
                        seen = f.sceneTarget.blocked ? Math.max(0, seen - step)
                                                     : Math.min(1, seen + step);
                        state[seenKey] = seen;
                        level = Math.min(level, seen);
                    } else if (state[seenKey] !== undefined) {
                        delete state[seenKey];
                    }
                    if (level < 1)
                        intent.dimmer = level;

                    // Width on subject: the angle that makes the beam this wide
                    // at this distance, placed within what the lens can do. A
                    // subject closer than the lens's narrowest can make small
                    // gets the narrowest; one further than its widest can make
                    // big gets the widest.
                    // The width wanted on the subject from this head
                    // (metres): the host works it out (FollowSpotFraming --
                    // the Framing from the person's height and this head's
                    // throw, or the Width on Subject; the pad's change in
                    // it). None: the beam angle, if one is set.
                    var width = f.sceneTarget.beamWidth !== undefined ? f.sceneTarget.beamWidth : 0;
                    var dist = f.sceneTarget.distance;
                    if (width > 0 && f.hasZoom && dist !== undefined && dist > 0.05) {
                        var want = 2 * Math.atan(width / 2 / dist) * 180 / Math.PI;
                        intent.zoom = zoomFor(f, want);
                    } else if (width <= 0 && f.hasZoom && angle > 0) {
                        intent.zoom = zoomFor(f, angle);
                    }
                    return intent;
                }

                // FREE-FLY (no target): the operator flies this head's angle from
                // centre with the stick.  Coherent for a single head; with no shared
                // point there is nothing to converge on.
                var panKey  = "pan_"  + f.id;
                var tiltKey = "tilt_" + f.id;

                // Sentinel until the first stick move leaves the deadzone, so the
                // scene retains DMX control until the operator actually flies it.
                if (state[panKey] === undefined) {
                    state[panKey]  = null;
                    state[tiltKey] = null;
                }

                // Degrees a second for each axis: the host's stage speed
                // over the head's throw to the middle of the stage (a speed
                // on the stage, the same both ways), else the old fallback
                // (a whole range a second at full throw).
                var panRate, tiltRate;
                if (hostVel) {
                    var p = f.pos || { x: 0, y: 0, z: 0 };
                    var dx = p.x - centre.x, dy = p.y - centre.y, dzz = p.z - centre.z;
                    var throwM = Math.max(1, Math.min(50, Math.sqrt(dx * dx + dy * dy + dzz * dzz)));
                    var degPerM = 180 / Math.PI / throwM;
                    panRate  =  vx * degPerM;
                    tiltRate = -vy * degPerM;     // up the stage: tilt as the stick pushed up did
                } else {
                    panRate  = xVel * f.panRange  * sen;
                    tiltRate = yVel * f.tiltRange * sen;
                }

                if (panRate !== 0.0 || tiltRate !== 0.0) {
                    if (state[panKey] === null) {
                        state[panKey]  = 0.5 * f.panRange;
                        state[tiltKey] = (0.5 + tiltBias) * f.tiltRange;
                    }
                    state[panKey]  = Math.min(f.panRange,  Math.max(0, state[panKey]  + panRate  * dt));
                    state[tiltKey] = Math.min(f.tiltRange, Math.max(0, state[tiltKey] + tiltRate * dt));
                }

                if (state[panKey] !== null) {
                    intent.pan  = state[panKey];
                    intent.tilt = state[tiltKey];
                }
                // No subject to size on: the beam angle alone, if set.
                if (f.hasZoom && angle > 0)
                    intent.zoom = zoomFor(f, angle);
            }

            // Position only here: no colour or dimmer in the intent, so the
            // scene's own Color/Dimmer palettes retain control (the exceptions
            // are the reach fade and the zoom for size above).
            return intent;
        });
    };

    return effect;
})()
