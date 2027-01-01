/*
  QLC+ Effect Script: Throw
  A ball of light flies from one place on the stage to another. There is no
  such light: the rig plays it. Each fixed light comes up as the ball passes
  through its light, the steps glow under it, the moving lights hold their
  beams on it, and it bursts where it lands.

  Where the ball is, and how much of each head is on it, is the host's work
  (effect.flies, Flight and LightCatch): inputs._light says where it is and
  whether it is winding up, flying or down, and inputs._caught how much of
  each head it has (0..1). This only decides how that looks.

  Each answer goes over what is under it by a share ("mix"): a light half in
  the ball is half the ball and half what the layers below give it, and one
  the ball isn't near is left alone. The layer's Color and Dimmer are the
  ball's. Where it lands, the burst is a ring as Ring makes them
  (SPREAD.ring()): a hard front with its light dying away behind it.

  Pure & testable: no Math.random; what it keeps in state is how far each
  head still is from going back (the Trail) and which color it last had.
*/
(function() {
    var effect = new Object;
    effect.apiVersion  = 1;
    effect.version     = 1;
    effect.name        = "Throw";
    effect.description = "A ball of light flies across the stage: the lights it passes come up, the moving lights follow it, and it bursts where it lands";
    effect.author      = "qlcconsole";
    effect.tab         = "Spread";
    effect.requires    = ["fire", "spread"];
    // Any light, whether it can point or not.
    effect.fixtureTypes   = ["light"];
    effect.flies          = true;       // inputs._light, inputs._caught
    effect.startPoint     = true;       // inputs._startFrom: each head from where it lands, for the burst
    effect.colourNames    = ["The Light", "The Landing"];
    effect.lifecycle      = "oneshot";
    effect.onFinish       = "release";
    effect.naturalDurationMs = 2350;
    effect.notes = "Put it on a layer with moving lights, pars, uplights or step bars, with an Aim for where it lands. From is who or what throws it: a staff throws from its top, a candle from its flame, a person from their chest. With nobody there it drops out of the air above the target. A light that cannot point comes up as the ball passes through its light, and goes back over the Trail. A light on the floor or in a step answers as the ball goes over it, a bar cell by cell. The moving lights aim at the ball and are lit only while their beams are on it. The layer's first colour is the light, its second the landing; with none it is a fire's. It is never brighter than the layer's Dimmer. It starts at once, whatever the cue's fade in is. It goes by the plot: a light has to be placed on it, and pointed. Lasers, flames, hazers and curtains never take part.";

    effect.targets = [
        { name: "from", label: "From", none: "Above the target",
          description: "Who or what throws it. With nobody it drops out of the air, straight down on where it lands", optional: true }
    ];

    effect.parameters = [
        { name: "flightTime", label: "Flight Time", description: "How long it is in the air, in seconds", unit: "s",
          min: 0.2, max: 10, defaultValue: 1.1, activeWhen: [{ param: "timedBy", is: [0] }] },
        { name: "size", label: "Size", description: "How near the ball a light has all of it. Further off it fades out over the light's own pool", unit: "cm",
          min: 15, max: 300, defaultValue: 60.96 },
        { name: "lands", label: "When It Lands", description: "Bursts: a ring of light runs out from there and is gone. Stays: the light rests there for as long as the layer plays. Goes Out: it is gone",
          defaultValue: 0, values: ["Bursts", "Stays", "Goes Out"] },
        { name: "windUp", label: "Wind Up", description: "How long it gathers where it starts before it flies, in seconds: time for the moving lights to get there", unit: "s",
          min: 0, max: 5, defaultValue: 0.3, tune: true },
        { name: "arc", label: "Arc", description: "How high over a straight line it goes, at the middle of the way", unit: "cm",
          min: 0, max: 600, defaultValue: 91.44, tune: true },
        { name: "trail", label: "Trail", description: "How long a light takes to go back once the ball has passed, in seconds", unit: "s",
          min: 0, max: 5, defaultValue: 0.35, tune: true },
        { name: "movers", label: "Moving Lights", description: "Follow It: they aim at the ball, each lit only while its beam is on it. Leave Them: they stay where the layer has them",
          defaultValue: 0, values: ["Follow It", "Leave Them"], tune: true },
        { name: "timedBy", label: "Timed By", description: "The Flight Time, or the cue's time: it lands as that is up, for the next cue to be what it sets off (the Flight Time, where the cue has none)",
          defaultValue: 0, values: ["Flight Time", "The Cue's Time"], tune: true },
        { name: "burstReach", label: "Burst Reach", description: "How far the ring runs from where it lands", unit: "cm",
          min: 50, max: 1500, defaultValue: 457.2, tune: true, activeWhen: [{ param: "lands", is: [0] }] },
        { name: "flicker", label: "Flicker", description: "0% a steady light, 100% a flame", unit: "%",
          min: 0, max: 100, defaultValue: 40, tune: true }
    ];

    var FLYING = 1, LANDED = 2;
    var BURSTS = 0, STAYS = 1;
    var BURST_S = 0.6;          // the ring's run (Flight::burstS())
    var RING = 1.83;            // how wide it is, in metres
    var SHOWN = 0.14;           // a light is in it for this long at least (seconds)
    var FLASH_S = 0.25;         // and it starts full: how long that is up inside it
    var LEFT = 0.35;            // of its light left at the end of its reach
    var FLAME = 6;              // the flame's speed: a thing in the air burns fast
    var ORANGE = { r: 255, g: 96, b: 0 }, HOT = { r: 255, g: 214, b: 140 };
    var KEYS = ["r", "g", "b", "w", "dimmer", "mix", "aimX", "aimY", "aimZ"], K = 9;

    function num(v, d) { return (v === undefined || v === null || isNaN(v)) ? d : Number(v); }
    function pick(L, i) { var c = L[i]; return c && c.r !== undefined ? c : null; }
    function mix(a, b, x) {
        return { r: a.r + (b.r - a.r) * x, g: a.g + (b.g - a.g) * x, b: a.b + (b.b - a.b) * x };
    }
    /** A fire's color with its brightness taken out: the level says that. */
    function fire(flame) {
        var c = FIRE.colour(0.35 + 0.5 * flame, 0, 1), top = Math.max(1, c.r, c.g, c.b);
        return { r: c.r * 255 / top, g: c.g * 255 / top, b: c.b * 255 / top };
    }

    effect.tick = function(fixtures, inputs, palettes, params, state) {
        var n = fixtures.length;
        var ball = inputs._light || { x: 0, y: 0, z: 0, stage: 0, since: 0, way: 0 };
        var caught = inputs._caught !== undefined ? new Float32Array(inputs._caught) : null;
        var lands = Math.round(num(params.lands, BURSTS));
        var trail = Math.max(0, num(params.trail, 0.35)), windUp = Math.max(0, num(params.windUp, 0.3));
        var back = trail > 0 ? num(inputs._dt, 0.02) / trail : 1;      // what the Trail takes a tick
        var follow = Math.round(num(params.movers, 0)) === 0;
        var down = ball.stage === LANDED;

        // How bright it is: the layer's Dimmer, and one flame for all of it.
        var look = palettes && palettes.look ? palettes.look : {};
        var flame = FIRE.flame(num(inputs._time, 0), 1.7, FLAME);
        var wild = Math.max(0, Math.min(1, num(params.flicker, 40) / 100));
        var bright = Math.max(0, Math.min(1, num(look.ownDimmer, 1))) * (1 - wild * (1 - flame));

        var L = look.colors || [], first = pick(L, 0), second = pick(L, 1);
        var light = first || fire(flame), landing = second || first || HOT;
        // A color wheel holds one: a flame's would have it hunt.
        var wheels = [first || ORANGE, second || first || ORANGE];

        // The ball itself: gathering, there, or gone.
        var there = ball.stage === 0 ? (windUp > 0 ? Math.min(1, ball.since / windUp) : 1)
                  : down && lands !== STAYS ? 0 : 1;
        if (down && lands === STAYS)
            light = mix(light, landing, Math.min(1, ball.since / BURST_S));

        // The ring: fast at first, and dimmer the further it is out.
        var bursting = down && lands === BURSTS;
        var u = bursting ? Math.min(1, ball.since / BURST_S) : 0;
        var reach = Math.max(0.5, num(params.burstReach, 457.2) / 100);
        var ringAt = reach * (1 - (1 - u) * (1 - u)), ringLight = bursting && ball.since < BURST_S ? 1 - (1 - LEFT) * u : 0;
        var ringWide = Math.max(RING, 2 * reach * (1 - u) / BURST_S * SHOWN);
        // A ring keeps the place it set out from, whoever walks on.
        if (!bursting)
            state.from = undefined;
        else if (state.from === undefined || state.from.length !== n)
            state.from = inputs._startFrom !== undefined ? new Float32Array(inputs._startFrom) : new Float32Array(0);

        var flash = bursting ? Math.max(0, 1 - ball.since / FLASH_S) : 0;

        // What the moving lights still have of it once it is gone.
        var tail = bursting ? BURST_S : 0;
        var gone = !down || lands === STAYS ? 0
                 : trail > 0 ? Math.max(0, Math.min(1, (ball.since - tail) / trail)) : ball.since >= tail ? 1 : 0;
        if (down && lands !== STAYS)
            state.done = ball.since >= tail + trail;

        var over = state.over, hue = state.hue;
        if (over === undefined || over.length !== n) {
            over = state.over = new Float32Array(n);    // how far each head is still over what is under it
            hue = state.hue = new Uint8Array(n);        // 0 the light, 1 the landing
        }

        // Answers as numbers when the host reads them (thousands of cells).
        var packed = typeof __packedAnswers !== "undefined" && __packedAnswers === true;
        var out, v;
        if (packed) {
            out = state.answers;
            if (out === undefined || out.values.length !== n * K)
                out = state.answers = { keys: KEYS, values: new Float64Array(n * K) };
            v = out.values;
            v.fill(NaN);
        } else {
            out = new Array(n);
        }

        for (var i = 0; i < n; i++) {
            var f = fixtures[i];
            var placed = caught !== null && i * 4 + 1 < caught.length && caught[i * 4 + 1] > 0;
            var share = placed ? caught[i * 4] : 0;
            var how, level = bright, isLanding;
            if (!packed)
                out[i] = {};
            if (f.hasPanTilt) {
                // On the ball all the way, and lit by as much of it as its beam has.
                if (!follow || !placed || gone >= 1)
                    continue;
                how = 1 - gone;
                isLanding = bursting;
                level *= share * (down ? (bursting ? 1 - (1 - LEFT) * u : 1) : there);
            } else {
                var now = share * there;
                isLanding = hue[i] === 1;
                if (ringLight > 0 && i < state.from.length) {
                    var behind = ringAt - state.from[i];            // less than 0: it has not come yet
                    var ring = behind < 0 ? 0 : ringLight * Math.max(SPREAD.ring(behind, ringWide, 0), flash);
                    if (ring > now)
                        now = ring;
                }
                how = Math.max(now, over[i] - back);
                if (now > 0 && now >= (over[i] - back) * (bursting ? 0.5 : 1))
                    isLanding = bursting;
                hue[i] = isLanding ? 1 : 0;
                if (how < 0.004) {
                    over[i] = 0;
                    continue;
                }
                over[i] = how;
            }
            var c = f.hasColorWheel && !f.hasRGB ? wheels[isLanding || (down && lands === STAYS) ? 1 : 0]
                                                 : isLanding ? landing : light;
            var white = f.headRGB === false && f.headWhite;     // a cell of white alone
            if (packed) {
                var j = i * K;
                v[j] = c.r; v[j + 1] = c.g; v[j + 2] = c.b;
                if (white) v[j + 3] = 255;
                v[j + 4] = level; v[j + 5] = how;
                if (f.hasPanTilt) { v[j + 6] = ball.x; v[j + 7] = ball.y; v[j + 8] = ball.z; }
            } else {
                var o = out[i];
                o.r = c.r; o.g = c.g; o.b = c.b;
                if (white) o.w = 255;
                o.dimmer = level; o.mix = how;
                if (f.hasPanTilt) { o.aimX = ball.x; o.aimY = ball.y; o.aimZ = ball.z; }
            }
        }
        return out;
    };

    return effect;
})()
