/*
  QLC+ Effect Script: Ring
  A ring of light that runs across the floor from one point, over whatever
  is already lit, and is gone: a foot that hits the floor (Stomp), a beat
  of the heart (Heartbeat), light rushing in to a person.

  The point is the layer's target (Starts From), centre stage without one,
  where it stands now: a person a follow spot is on, or a cue is moving, is
  where they have walked to. A ring that runs out keeps the place it set
  out from, however far they have walked since: a wave on water does not
  turn. The next one sets out from the new place. One that runs in closes
  on where they are now.

  The ring: its front moves at one speed, so that it reaches the farthest
  light in the Ring Time, and a light is lit while the front is up to one
  Ring Width past it (lib/spread.js SPREAD.ring()). Never less than SHOWN
  seconds, however narrow and fast: a light that is on for one frame is a
  glitch, not a ring. All of it in metres on the floor, each pixel of a
  pixel bar by its own place.

  What a light shows:
  - With colours of its own (a Colour under the effect), or in a layer
    with no Colour: the ring goes OVER what is there. A light it is on
    goes that far towards the ring's colour, a light it is not on is left
    alone ("mix", EFFECTSCRIPT_API.md). The second colour, if there is one,
    is the ring's tail.
  - In the layer's Colour: the ring would be that colour over that colour,
    and nobody would see it. So there the layer's light IS the ring: it
    comes up where the ring is, and is down at Between Rings elsewhere.
  Moving lights get colour and level only, they never turn. A relay, a
  flame and a laser are not lights to pulse: left alone.

  When: rings start at the Rate, or on the beat; a heartbeat is a strong
  ring and a softer one close behind it. Runs: Once plays one of them and
  ends when the last ring is off the last light (effect.runSteps with
  state.__staggerLag).

  Fast: the host measures the distances and sorts the lights by them
  (effect.startPoint), so a tick looks only at the lights a ring is on.
*/
(function() {
    var effect = new Object;
    effect.apiVersion  = 1;
    effect.version     = 1;
    effect.name        = "Ring";
    effect.description = "A ring of light runs out from a point, or in to it: a stomp, a heartbeat";
    effect.tab         = "Spread";
    effect.author      = "qlcconsole";
    effect.requires    = ["spread"];
    effect.startPoint  = true;      // inputs._startFrom, _startOrder, _startFar
    effect.colourNames = ["Ring", "Tail"];
    effect.naturalDurationMs = 2000;
    effect.runSteps    = { rate: "rate", timing: "timing", division: "division", perBeat: [0.25, 0.5, 1, 2] };
    effect.notes = "A ring of light runs out across the lights from one point: the layer's target (Starts From), or centre stage without one. Put a follow spot on the same target and the ring starts wherever that person has walked to. Direction: In runs it the other way, closing on that point. Beat: Heartbeat makes each ring a strong one with a softer one right behind it, then a rest. Ring Time is how long a ring takes to the farthest light, Ring Width how wide it is on the floor, Fade With Distance how much weaker it is out there. Give it a colour of its own (Ring, and Tail for what trails behind it) and it runs over whatever is lit and leaves it as it was. In the layer's own Colour the layer's light is the ring: Between Rings says how much of it stays on elsewhere. A ring keeps the place it set out from while the person walks on; one running in closes on where they are now. Runs: Once is one ring (or one heartbeat). Stomp and Heartbeat in the list are this effect, ready set. Needs the lights placed in the 2D plan.";
    effect.fixtureTypes = [
        "rgb", "rgbw", "rgba", "rgbwa", "rgbwauv",
        "wash", "spot", "beam", "dimmer", "color", "colorwheel",
        "moving", "mover", "movers"
    ];

    effect.inputs = [];
    effect.palettes = [];

    effect.parameters = [
        { name: "direction", label: "Direction", description: "Out: the ring runs out from where it starts. In: it closes on it, from the farthest light",
          defaultValue: 0, values: ["Out", "In"] },
        { name: "beat",      label: "Beat",      description: "One ring at a time, or a heartbeat: a strong ring with a softer one right behind it, then a rest",
          defaultValue: 0, values: ["One Ring", "Heartbeat"] },
        { name: "rate",      label: "Rate",      description: "Rings (or heartbeats) a second, per beat on a speed master",
          type: "float", min: 0.05, max: 8, defaultValue: 0.5,
          activeWhen: [{ param: "timing", is: [1] }] },
        { name: "ringTime",  label: "Ring Time", description: "Seconds a ring takes to reach the farthest light",
          type: "float", min: 0.1, max: 20, defaultValue: 1.5 },
        { name: "width",     label: "Ring Width", description: "How wide the ring is on the floor",
          unit: "cm", min: 10, max: 2000, defaultValue: 243.84 },
        { name: "weaker",    label: "Fade With Distance", description: "How much weaker a ring is at the farthest light than where it starts: 0% as strong all the way",
          unit: "%", min: 0, max: 100, defaultValue: 40 },
        { name: "ringIntensity", label: "Intensity", description: "How bright the ring is at its strongest: 100% at full",
          unit: "%", min: 0, max: 100, defaultValue: 100 },
        { name: "timing",    label: "Timing",    description: "On the Beat of the tempo, or free at the Rate", tune: true,
          defaultValue: 1, values: ["On the Beat", "Free"] },
        { name: "division",  label: "On the Beat", description: "How often a ring (or heartbeat) sets out on the beat", tune: true,
          defaultValue: 2, values: ["Every Bar", "Every 2 Beats", "Every Beat", "Twice a Beat"],
          activeWhen: [{ param: "timing", is: [0] }] },
        { name: "reach",     label: "Reach",     description: "How far a ring goes, of the way to the farthest light", tune: true,
          unit: "%", min: 5, max: 100, defaultValue: 100 },
        { name: "soft",      label: "Softness",  description: "0%: a hard front with its light dying away behind it. 100%: up and down again evenly", tune: true,
          unit: "%", min: 0, max: 100, defaultValue: 60 },
        { name: "between",   label: "Between Rings", description: "In the layer's own Colour: how much of the layer's light stays on where no ring is. (A ring with a colour of its own leaves what is there alone.)", tune: true,
          unit: "%", min: 0, max: 100, defaultValue: 0 }
    ];

    var PER_BEAT = [0.25, 0.5, 1, 2];
    var WHITE = { r: 255, g: 255, b: 255 };
    var SHOWN = 0.14;           // a light is on for this long at least (seconds)
    var LEAST = 0.5;            // everything in one place: a ring still has this far to go (metres)
    var SECOND = 0.32;          // a heartbeat's second ring: this long after the first (seconds) ...
    var SECOND_MOST = 0.35;     // ... or this share of the beat, when beats come faster
    var SECOND_LEVEL = 0.6;     // and this strong
    var LATE = 0.25;            // started this little into a beat, its ring still sets out
    var NOTHING = 0.004;        // under a DMX step
    var MOST = 24;              // rings about at once, at most
    var TAILS = 32;             // steps from the ring's colour to its tail's
    var KINDS = 64;             // kindOf()'s, at most
    var STEPS = 1024;           // steps across a ring

    var num = SPREAD.num;
    function clamp(v, lo, hi) { return v < lo ? lo : (v > hi ? hi : v); }
    function share(v, d) { return clamp(num(v, d), 0, 100) / 100; }

    /* Where the rings are in their count: pos goes up by one a ring (or a
       heartbeat), sps is how much a second. */
    function clock(params, inputs, state) {
        var bpm = num(inputs._bpm, 0);
        if (Math.round(num(params.timing, 1)) === 0 && bpm > 0) {
            var per = PER_BEAT[clamp(Math.round(num(params.division, 2)), 0, PER_BEAT.length - 1)];
            return { pos: num(inputs._beatPos, 0) * per, sps: per * bpm / 60 };
        }
        var rate = Math.max(0.001, num(params.rate, 0.5));
        return { pos: num(inputs._time, 0) * rate, sps: rate * num(inputs._timeRate, 1) };
    }

    /* The rings on their way, and those setting out now. Each knows which
       beat it is of (its age follows from that, so late frames change
       nothing); one from before the effect started again (a stomp on a
       stomp) or its tempo jumped runs out on its own. */
    function rings(c, heart, runs, state) {
        var R = state.rings;
        if (R === undefined)
            R = state.rings = [];
        var first = state.pos === undefined;
        var step = first ? 0 : c.pos - state.pos;
        var jumped = !first && (step < -1e-6 || step > 1.5);
        var paused = !(c.sps > 0);
        if (first || jumped) {
            for (var j = 0; j < R.length; j++)
                R[j].k = -1;
            var at = Math.floor(c.pos + 1e-6);
            var late = paused ? 0 : (c.pos - at) / c.sps;
            // Counted (Runs: Once), it starts at 0 and plays each. Going round, not one half over.
            state.next = runs > 0 ? (first || step < 0 ? 0 : at + 1) : late <= LATE && !(jumped && step > 0) ? at : at + 1;
        }
        var dt = first || jumped || paused ? 0 : step / c.sps;
        if (jumped)
            dt = 0.02;
        state.pos = c.pos;
        for (; state.next <= c.pos + 1e-6 && (!(runs > 0) || state.next < runs); state.next++) {
            var gap = Math.min(SECOND, SECOND_MOST / Math.max(1e-6, c.sps));
            R.push({ k: state.next, wait: 0, level: 1, age: 0, from: null });
            if (heart)
                R.push({ k: state.next, wait: gap, level: SECOND_LEVEL, age: 0, from: null });
        }
        while (R.length > MOST)
            R.shift();
        for (var i = 0; i < R.length; i++) {
            var r = R[i];
            if (r.k < 0)
                r.age += dt;
            else if (!paused)
                r.age = (c.pos - r.k) / c.sps - r.wait;
        }
        return R;
    }

    /* What a light of each kind shows at the ring's full, a row a step from
       the ring's colour to its tail's: kept until a colour or the Intensity
       changes. The kinds are the heads that show a colour the same way. */
    function kindOf(f) {
        if (f.switches || f.isLaser)
            return -1;
        return (f.heads > 1 ? 1 : 0) | (f.headRGB === false ? 2 : 0) | (f.headWhite ? 4 : 0)
             | (f.hasDimmer ? 8 : 0) | (f.hasColorWheel ? 16 : 0) | (f.hasRGB ? 32 : 0);
    }
    function kinds(fixtures, state) {
        var K = state.kinds;
        // Asked again now and then: a light's kind changes with its mode.
        if (K !== undefined && K.kind.length === fixtures.length && --K.good > 0)
            return K;
        var n = fixtures.length;
        K = { kind: new Int8Array(n), rep: {}, wheels: [], good: 50, table: null, key: "" };
        for (var i = 0; i < n; i++) {
            var k = fixtures[i] ? kindOf(fixtures[i]) : -1;
            K.kind[i] = k;
            if (k >= 0 && K.rep[k] === undefined)
                K.rep[k] = fixtures[i];
            if (k >= 0 && (k & 16) && !(k & 32) && !(k & 1))
                K.wheels.push(i);
        }
        state.kinds = K;
        return K;
    }
    function shown(K, k, tail, c1, c2, inten) {
        var u = tail / TAILS;
        var c = { r: Math.round(c1.r + (c2.r - c1.r) * u), g: Math.round(c1.g + (c2.g - c1.g) * u),
                  b: Math.round(c1.b + (c2.b - c1.b) * u) };
        // (A wheel keeps the ring's own colour: it can't fade to the tail's.)
        var o = SPREAD.light(K.rep[k], c, inten, false, c1);
        return [num(o.r, NaN), num(o.g, NaN), num(o.b, NaN), num(o.w, NaN), num(o.dimmer, NaN)];
    }
    /* All of them, one after another: five numbers (OVER's, NaN for one a
       light is not sent) by kind and step. */
    function shownTable(K, c1, c2, inten) {
        var T = new Float64Array(KINDS * (TAILS + 1) * 5);
        for (var k in K.rep)
            for (var t = 0; t <= TAILS; t++)
                T.set(shown(K, Number(k), t, c1, c2, inten), (k * (TAILS + 1) + t) * 5);
        return T;
    }
    /* The ring's light from its front to its back, in STEPS: read from here
       a head, not worked out. */
    function profile(soft, state) {
        var p = state.profile;
        if (p === undefined || p.soft !== soft) {
            p = state.profile = { soft: soft, at: new Float64Array(STEPS + 2) };
            for (var i = 0; i < STEPS; i++)
                p.at[i] = SPREAD.ring(i, STEPS, soft);
        }
        return p.at;
    }

    var OVER = ["r", "g", "b", "w", "dimmer", "mix"];
    var LAYER = ["dimmer", "level"];

    /* A block of answers, a row a head. */
    function block(keys, n, state) {
        var P = state.block;
        if (P === undefined || P.keys !== keys || P.values.length !== n * keys.length)
            P = state.block = { keys: keys, values: new Float64Array(n * keys.length) };
        return P;
    }
    /* The block as the host takes it, or an object a head for one that takes
       no block. */
    function answer(P, n) {
        if (typeof __packedAnswers !== "undefined" && __packedAnswers === true)
            return P;
        var out = new Array(n), m = P.keys.length;
        for (var i = 0; i < n; i++) {
            var a = out[i] = {};
            for (var j = 0; j < m; j++)
                if (P.values[i * m + j] === P.values[i * m + j])
                    a[P.keys[j]] = P.values[i * m + j];
        }
        return out;
    }

    effect.tick = function(fixtures, inputs, palettes, params, state) {
        var n = fixtures.length;
        if (n === 0)
            return [];
        state = state || {};
        var c = clock(params, inputs, state);
        var heart = Math.round(num(params.beat, 0)) === 1;
        var inward = Math.round(num(params.direction, 0)) === 1;
        var time = clamp(num(params.ringTime, 1.5), 0.05, 60);
        var width = Math.max(0.05, num(params.width, 243.84) / 100);
        var weaker = share(params.weaker, 40);
        var reach = Math.max(0.05, share(params.reach, 100));
        var soft = share(params.soft, 60);
        var inten = share(params.ringIntensity, 100);
        var look = palettes.look || {};
        var colours = look.colors || [];
        var own = num(look.ownColors, 0) > 0;
        if (look.ownDimmer !== undefined)
            inten *= clamp(look.ownDimmer, 0, 1);
        // The layer's own light is the ring, where the ring has no colour but the layer's.
        var layer = !own && colours.length > 0;
        var c1 = !layer && colours.length > 0 ? colours[0] : WHITE;
        var c2 = !layer && colours.length > 1 ? colours[1] : c1;

        var runs = num(inputs._runs, 0);
        var R = rings(c, heart, runs, state);
        var K = kinds(fixtures, state);
        var key = [c1.r, c1.g, c1.b, c2.r, c2.g, c2.b, inten].join();
        if (K.key !== key) {
            K.key = key;
            K.table = shownTable(K, c1, c2, inten);
        }
        if (inputs._startFrom !== state.startBuffer) {
            state.startBuffer = inputs._startFrom;
            state.start = { d: new Float32Array(inputs._startFrom), order: new Int32Array(inputs._startOrder),
                            far: num(inputs._startFar, 0) };
        }
        var now = state.start;

        /* The answers, a ring at a time: a head under two rings has the one
           that lights it more. In the layer's own Colour every light starts
           down at Between Rings; else only those a ring is on are answered. */
        var between = share(params.between, 0);
        var top = Math.max(between, inten) - between;
        var P = block(layer ? LAYER : OVER, n, state), vals = P.values;
        if (layer)
            vals.set(atRest(n, K, between, state));
        else
            vals.fill(NaN);
        var prof = profile(soft, state), kind = K.kind, T = K.table, fades = c2 !== c1;
        var was = -1, red = NaN, green = NaN, blue = NaN, white = NaN, dimmer = NaN, more = false;
        var last = 0;           // when the last ring there is will be over, in seconds from its beat
        for (var q = R.length - 1; q >= 0; q--) {
            var ring = R[q];
            if (ring.age < 0)
                continue;       // a heartbeat's second, still to come
            // Out: from where it set out. In: on where they are now.
            if (ring.from === null || inward)
                ring.from = now;
            var at = ring.from;
            if (at.d.length !== n) {
                R.splice(q, 1);         // other lights now
                continue;
            }
            var far = Math.max(LEAST, at.far * reach);
            var speed = far / time;
            var w = Math.max(width, speed * SHOWN);
            if (ring.age > time + w / speed) {
                R.splice(q, 1);
                continue;
            }
            var front = speed * ring.age;
            // The distances it is on now: found by halves, nearest first.
            var lo = inward ? far - front : front - w;
            var hi = inward ? far - front + w : front;
            hi = Math.min(hi, inward ? far : far + w);
            var d = at.d, order = at.order, a = 0, b = order.length;
            while (a < b) {
                var mid = (a + b) >> 1;
                if (d[order[mid]] < lo - 1e-4) a = mid + 1; else b = mid;
            }
            var perM = STEPS / w, level = ring.level, less = weaker / far, count = order.length;
            var from = inward ? lo : front;     // the front; behind it is into the ring
            hi += 1e-4;
            for (var m = a; m < count; m++) {
                var i = order[m], di = d[i];
                if (di > hi)
                    break;
                var k = kind[i];
                if (k < 0)
                    continue;
                var x = (inward ? di - from : from - di) * perM;
                x = x > 0 ? x + 0.5 | 0 : 0;
                if (x > STEPS)
                    continue;
                var v = prof[x] * level;
                if (di > far)
                    v *= (1 - weaker) * Math.max(0, 1 - (di - far) / w);    // past its reach it dies away
                else
                    v *= 1 - less * di;
                if (v < NOTHING)
                    continue;
                if (layer) {
                    v = between + top * v;
                    var at1 = i * 2 + ((k & 9) === 9 ? 1 : 0);
                    if (v > vals[at1])
                        vals[at1] = v;
                    continue;
                }
                var j = i * 6;
                if (v <= vals[j + 5])
                    continue;
                var t = (k * (TAILS + 1) + (fades ? x * TAILS / STEPS + 0.5 | 0 : 0)) * 5;
                if (t !== was) {
                    // Nearest first, so heads side by side mostly show the same.
                    was = t;
                    red = T[t];
                    green = T[t + 1];
                    blue = T[t + 2];
                    white = T[t + 3];
                    dimmer = T[t + 4];
                    more = white === white || dimmer === dimmer;
                }
                vals[j] = red;
                vals[j + 1] = green;
                vals[j + 2] = blue;
                if (more) {
                    vals[j + 3] = white;
                    vals[j + 4] = dimmer;
                }
                vals[j + 5] = v;
            }
        }
        /* Runs: Once: until the last ring is off the last light, not just
           the beat it set out on (the start is where it is now). */
        if (runs > 0) {
            var f0 = Math.max(LEAST, now.far * reach), s0 = f0 / time;
            last = time + Math.max(width, s0 * SHOWN) / s0
                 + (heart ? Math.min(SECOND, SECOND_MOST / Math.max(1e-6, c.sps)) : 0);
            state.__staggerLag = Math.max(0, last * c.sps - 1);
        } else
            state.__staggerLag = 0;

        // A colour wheel turns to the ring's colour once, in the dark or not,
        // not there and back a beat.
        if (!layer)
            for (var h = 0; h < K.wheels.length; h++) {
                var g = K.wheels[h] * 6;
                if (vals[g + 5] >= 0)
                    continue;
                for (var e = 0; e < 5; e++)
                    vals[g + e] = T[kind[K.wheels[h]] * (TAILS + 1) * 5 + e];
                vals[g + 5] = 0;
            }
        return answer(P, n);
    };

    /* In the layer's own Colour: its light, up where a ring is and down at
       Between Rings elsewhere. A pixel of a bar with one dimmer for all of
       them by its own colour's level, everything else by its dimmer. */
    function atRest(n, K, between, state) {
        var rest = state.rest;
        if (rest === undefined || rest.kinds !== K.kind || rest.between !== between) {
            rest = state.rest = { kinds: K.kind, between: between, values: new Float64Array(n * 2) };
            rest.values.fill(NaN);
            for (var i = 0; i < n; i++)
                if (K.kind[i] >= 0)
                    rest.values[i * 2 + ((K.kind[i] & 9) === 9 ? 1 : 0)] = between;
        }
        return rest.values;
    }

    return effect;
})()
