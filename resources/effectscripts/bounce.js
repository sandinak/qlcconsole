/*
  QLC+ Effect Script: Bounce
  One beam, passed from light to light on the beat: each light shines on the
  next one, and that is the one that has it next.

  Which light can pass it to which, and the way round them all, is the host's
  work (effect.bounces, BounceRoute): it comes in as inputs._bounce, with
  where each head really points now in inputs._beams. This keeps the time:
  whose turn it is, which of the last beams stay up, and where each light
  waits, dark, for its next turn.

  A light comes up only once its beam is on the light it is passed to, so a
  head that is too slow is late or dark: it never sweeps across the stage.

  A share of what the layer gives each light: its colour and its Dimmer stay
  the layer's, and it is never brighter than that.

  docs/design/BOUNCE.md
*/
(function() {
    var effect = new Object;
    effect.apiVersion  = 3;
    effect.name        = "Bounce";
    effect.description = "One beam goes from light to light on the beat, as if each passed it on to the next";
    effect.author      = "qlcconsole";
    effect.requires    = ["matrix"];
    // Lights that point, never a laser.
    effect.fixtureTypes  = ["moving", "pointing"];
    effect.bounces       = true;
    effect.playsPalettes = true;    // the layer's colours, one a bounce
    effect.runSteps      = MATRIX.runSteps();   // Once is one bounce
    effect.notes = "Put it on a layer of moving lights. On every step one light comes up with its beam on the next light, then that light has it: the beam bounces round the rig. It goes by the plot: each light has to be placed on it. It only passes the beam where the head can reach, nothing on the stage is in between, and the beam does not come down on the audience behind the light; a light with no such way is left dark, and the layer's page says which and why. While it is dark a light turns to its next place, so nothing sweeps across the stage. New Each Round takes another way through the lights every time round. Same Each Round always takes the same way, so no head has to move: use it when the music is quicker than the heads are. Beams Held keeps the last few beams up: a path that grows and lets go of its end, or with every light held and Same Each Round, a web. A layer with two or more colors gives each bounce the next one. If the layer has an Aim and the effect runs once or N times, the last bounce lands on the Aim target. The beams are seen in haze. It is never brighter than the layer's own Dimmer. Lasers, flames and hazers never take part.";

    effect.parameters = [
        { name: "timing",   label: "Timing", description: "Bounce on the beat, or free at Speed", defaultValue: 0, values: MATRIX.TIMINGS },
        { name: "division", label: "Division", description: "On the beat: how often it bounces", defaultValue: 2, values: MATRIX.DIVISIONS,
          activeWhen: [{ param: "timing", is: [0] }] },
        { name: "speed",    label: "Speed", description: "Free: bounces a second (per beat on a speed master)", min: 0.1, max: 10, defaultValue: 2,
          activeWhen: [{ param: "timing", is: [1] }] },
        { name: "path",     label: "Path", description: "New Each Round: another way through the lights every time round. Same Each Round: always the same way, so no head has to move, however fast it goes",
          defaultValue: 0, values: ["New Each Round", "Same Each Round"] },
        { name: "held",     label: "Beams Held", description: "How many of the last beams stay up. 1 is one beam; more is a path that lets go of its end. A light lets go sooner when it has to turn for its next one",
          min: 1, max: 24, defaultValue: 1 },
        { name: "colors",   label: "Colors", description: "With two or more colors on the layer: the next one on every bounce, or each light as the layer has it",
          defaultValue: 0, values: ["Next Each Bounce", "As the Layer Has Them"] },
        { name: "fade",     label: "Fade Out", description: "How long a beam takes to go once it is let go of, in seconds. Shorter when the light has to turn for its next one", unit: "s",
          min: 0, max: 5, defaultValue: 0.2 },
        { name: "older",    label: "Oldest Beam", description: "The level of the oldest beam held, as a share of the newest one's", unit: "%",
          min: 0, max: 100, defaultValue: 40, tune: true, activeWhen: [{ param: "held", not: [1] }] },
        { name: "house",    label: "Into the House", description: "Never: no beam that would come down on the audience behind the light it is passed to. Allowed: such a beam may be used too",
          defaultValue: 0, values: ["Never", "Allowed"], tune: true },
        { name: "pattern",  label: "Pattern", description: "Which way round. 0 is this effect's own; another number is another way, the same every time",
          min: 0, max: 999, defaultValue: 0, tune: true }
    ];

    var num = MATRIX.num;

    /** The bounce it is on, counted from the first (0): a tempo or a speed
     *  that changes never skips one, or the heads would not be there. */
    function count(inputs, params, state) {
        var onBeat = Math.round(num(params.timing, 0)) === 0 && num(inputs._bpm, 0) > 0
                     && inputs._beatPos !== undefined;
        var perBeat = MATRIX.perBeat(params.division), speed = Math.max(0.01, num(params.speed, 2));
        var bpm = num(inputs._bpm, 0), rate = num(inputs._timeRate, 1);
        // How long a bounce is (ms): what a head has to turn in.
        state.ms = 1000 / Math.max(1e-3, onBeat ? bpm / 60 * perBeat : speed * (rate > 0 ? rate : 1));
        if (num(inputs._runs, 0) > 0) {
            var c = MATRIX.clock(inputs, speed, onBeat, perBeat);
            // Its last frame, which Hold keeps, is the last beam, up.
            state.ended = c.off;
            state.step = MATRIX.clamp(Math.floor(c.pos + 1e-6), 0, num(inputs._runs, 1) - 1);
            return state.step;
        }
        state.ended = false;
        var how = onBeat ? perBeat : 0, pos;
        if (onBeat) {
            pos = num(inputs._beatPos, 0) * perBeat;
        } else {
            var t = num(inputs._time, 0);
            state.pos = num(state.pos, 0) + Math.max(0, t - num(state.t, t)) * speed;
            state.t = t;
            pos = state.pos;
        }
        var step = Math.floor(pos + 1e-6);
        if (state.step === undefined) {
            state.step = 0;
        } else if (state.how === how && step !== state.at) {
            var on = step - state.at;           // (a clock put back goes one on)
            state.step += on > 0 && on < 8 ? on : 1;
        }
        state.how = how;
        state.at = step;
        return state.step;
    }

    effect.tick = function(fixtures, inputs, palettes, params, state) {
        var n = fixtures.length, i, l, k;
        var b = inputs._bounce, out = new Array(n);
        // Fewer than two lights that can pass it on: the layer as it is.
        if (b === undefined || b.turn.length < 2) {
            for (i = 0; i < n; i++) out[i] = {};
            return out;
        }
        var now = count(inputs, params, state);
        var turns = b.turn.length, lights = b.has.length;
        if (state.built !== b.built || state.lights !== lights) {
            // Another route: what is still up goes out where it is.
            var level = new Float64Array(lights), aim = new Array(lights), shows = new Int32Array(lights).fill(-1);
            var color = new Int32Array(lights);
            for (l = 0; l < lights && state.level !== undefined && l < state.level.length; l++) {
                level[l] = state.level[l];
                aim[l] = state.aim[l];
                color[l] = state.color[l];
            }
            state.level = level; state.aim = aim; state.shows = shows; state.color = color;
            state.built = b.built; state.lights = lights;
        }

        var held = Math.max(1, Math.round(num(params.held, 1)));
        var fade = Math.max(0, num(params.fade, 0.2)) * 1000;
        var older = MATRIX.clamp(num(params.older, 40) / 100, 0, 1);
        var runs = num(inputs._runs, 0), end = inputs._bounceEnd;
        var dt = num(inputs._dt, 0.02) * 1000;
        var beams = inputs._beams !== undefined ? new Float32Array(inputs._beams) : null;

        function lightOf(turn) { return b.turn[((turn % turns) + turns) % turns]; }
        /** Where the light of bounce @p turn shines: on the next one, or on
         *  the layer's Aim for the last of a run. */
        function target(turn) {
            if (end !== undefined && runs > 0 && turn === runs - 1)
                return end;
            var to = lightOf(turn + 1) * 3;
            return [b.at[to], b.at[to + 1], b.at[to + 2]];
        }
        /** Whether head @p l points at @p p by now. */
        function there(l, p) {
            // (Nothing comes after a run's last frame: now or never.)
            if (state.ended || beams === null || beams.length < l * 4 + 4 || beams[l * 4 + 3] === 0)
                return true;
            var x = p[0] - b.at[l * 3], y = p[1] - b.at[l * 3 + 1], z = p[2] - b.at[l * 3 + 2];
            var d = Math.sqrt(x * x + y * y + z * z);
            return d < 1e-3 || (x * beams[l * 4] + y * beams[l * 4 + 1] + z * beams[l * 4 + 2]) / d
                               >= beams[l * 4 + 3];
        }

        /* Each light's own: the bounce it has or had last, and the next one
           it turns to. A run that ends has no turns after its last. */
        var had = new Int32Array(lights).fill(-1), next = new Int32Array(lights).fill(-1);
        for (k = now; k >= 0 && k > now - turns; k--)
            if (had[lightOf(k)] < 0 && (runs === 0 || k < runs)) had[lightOf(k)] = k;
        for (k = now + 1; k <= now + turns; k++)
            if (next[lightOf(k)] < 0 && (runs === 0 || k < runs)) next[lightOf(k)] = k;

        var level = state.level, aim = state.aim, shows = state.shows, color = state.color;
        for (l = 0; l < lights; l++) {
            if (!b.has[l]) { level[l] = 0; continue; }
            var turn = had[l], coming = next[l], want = 0, free = Infinity;
            if (coming >= 0) {
                // How long after its turn began it has to set off for the next.
                var gap = turn >= 0 ? coming - turn : Infinity;
                free = gap * state.ms - num(b.travel[coming % turns], 0);
            }
            var ago = now - turn;
            var has = turn >= 0 && ago < held
                      && (ago === 0 || (ago + 1) * state.ms <= free + 1);
            if (has) {
                if (shows[l] !== turn) {
                    // Its turn: dark until its beam is on the next light.
                    var p = target(turn);
                    aim[l] = p;
                    color[l] = turn;
                    if (there(l, p)) {
                        shows[l] = turn;
                        level[l] = 1;
                    } else {
                        level[l] = 0;
                    }
                }
                if (shows[l] === turn)
                    want = held > 1 ? 1 - (1 - older) * ago / (held - 1) : 1;
            }
            if (level[l] > want) {
                // Out by the time it has to turn.
                var left = has ? fade : Math.min(fade, Math.max(0, free - held * state.ms));
                level[l] = left > 0 ? Math.max(want, level[l] - dt / left) : want;
            } else if (has && shows[l] === turn) {
                level[l] = want;
            }
            // Dark: on to its next place, in its next colour.
            if (!has && level[l] <= 0 && coming >= 0) {
                aim[l] = target(coming);
                color[l] = coming;
            }
        }

        var each = Math.round(num(params.colors, 0)) === 0;
        for (i = 0; i < n; i++) {
            var f = fixtures[i], o = {};
            l = b.of[i];
            var v = l >= 0 ? level[l] : 0;
            if (l >= 0 && aim[l] !== undefined) {
                o.aimX = aim[l][0]; o.aimY = aim[l][1]; o.aimZ = aim[l][2];
            }
            // An arm by its own LEDs (the dimmer, if any, is the whole
            // light's); a light with one head by its dimmer.
            var cell = f.heads > 1 && (f.headRGB !== false || f.headWhite);
            var c = each && l >= 0 && f.look !== undefined && f.look.length > 1
                    ? f.look[color[l] % f.look.length] : undefined;
            if (c !== undefined) {
                var by = cell || !f.hasDimmer ? v : 1;
                for (var e in c) o[e] = Math.round(c[e] * by);
                if (by !== v || !cell && f.hasDimmer) o.dimmer = v;
            } else if (cell) {
                o.level = v;
            } else {
                o.dimmer = v;
            }
            out[i] = o;
        }
        return out;
    };

    return effect;
})()
