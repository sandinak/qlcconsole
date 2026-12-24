/*
  QLC+ Effect Script: Step Climb
  Light climbs the steps a row at a time and drops back to the bottom:
  one step lit with a short tail, the steps filling up, or up and back
  down. A step is a level of the rig: the lights at one height on the
  plot (then one depth, then one row of the grid when nothing is placed).

  Pure & testable: driven by the beat clock / inputs._time.
*/
(function() {
    var effect = new Object;
    effect.apiVersion  = 1;
    effect.name        = "Step Climb";
    effect.description = "Light climbs the steps row by row, then drops back";
    effect.author      = "qlcconsole";
    effect.requires    = ["matrix"];
    effect.fixtureTypes = ["matrix", "rgb", "dimmer"];
    effect.notes = "Light climbs the steps a row at a time and drops back to the bottom. A step is every light at one height on the plot (one depth where they are all at one height; one row of the grid where nothing is placed). Pattern: one step lit with a tail behind it, the steps filling up, or up and back down. Climb: how long one climb takes, on the beat or free at Speed climbs a second. Tail: how many steps fade behind. Direction: up, or down from the top. Colour: the look's first colour, or a colour a step through the look's colours.";

    var CLIMB_BEATS = [1, 2, 4, 8, 16];

    effect.parameters = [
        { name: "timing",    label: "Timing", description: "Keep to the beat, or free at Speed", defaultValue: 0, values: MATRIX.TIMINGS },
        { name: "climb",     label: "Climb", description: "On the beat: how long one climb takes", defaultValue: 2,
          values: ["1 beat", "2 beats", "1 bar", "2 bars", "4 bars"] },
        { name: "speed",     description: "Free: climbs a second (per beat on a speed master)", min: 0.05, max: 4, defaultValue: 0.5 },
        { name: "pattern",   description: "How it climbs", defaultValue: 0,
          values: ["One step and a tail", "Fill up", "Up and back down"] },
        { name: "tail",      description: "Steps fading behind", min: 0, max: 6, defaultValue: 1 },
        { name: "direction", description: "Which way it climbs", defaultValue: 0, values: ["Up", "Down"] },
        { name: "colour",    description: "Colour", defaultValue: 0,
          values: ["The look's first colour", "A colour a step"] }
    ].concat(MATRIX.whiteParams(0));

    var num = MATRIX.num;

    effect.tick = function(fixtures, inputs, palettes, params, state) {
        var n = fixtures.length;
        if (n === 0) return [];
        var cv = MATRIX.canvas(fixtures);

        // The steps: by height, else depth, else grid row (row 0 the top).
        var i, key = new Array(n), byZ = false, byY = false;
        var z0 = null, y0 = null;
        for (i = 0; i < n; i++) {
            var p = fixtures[i].pos;
            if (!p) continue;
            if (z0 === null) { z0 = num(p.z, 0); y0 = num(p.y, 0); }
            if (Math.abs(num(p.z, 0) - z0) > 0.02) byZ = true;
            if (Math.abs(num(p.y, 0) - y0) > 0.02) byY = true;
        }
        for (i = 0; i < n; i++) {
            var f = fixtures[i], q = f.pos || { x: 0, y: 0, z: 0 };
            var g = f.grid || { row: 0 };
            // Bottom step first: the lowest, else the most downstage, else
            // the bottom row of the grid.
            if (byZ) key[i] = Math.round(num(q.z, 0) * 20);
            else if (byY) key[i] = Math.round(num(q.y, 0) * 20);
            else key[i] = -num(g.row, 0);
        }
        var levels = key.slice().sort(function(a, b) { return a - b; });
        var uniq = [];
        for (i = 0; i < levels.length; i++)
            if (i === 0 || levels[i] !== levels[i - 1]) uniq.push(levels[i]);
        var L = uniq.length, place = {};
        for (i = 0; i < L; i++) place[uniq[i]] = i;

        var onBeat = Math.round(num(params.timing, 0)) === 0;
        var beats = CLIMB_BEATS[MATRIX.clamp(Math.round(num(params.climb, 2)), 0, 4)];
        var clk = MATRIX.clock(inputs, num(params.speed, 0.5), onBeat, 1 / beats);
        var u = clk.pos - Math.floor(clk.pos);
        var pattern = Math.round(num(params.pattern, 0));
        var tail = Math.max(0, Math.round(num(params.tail, 1)));
        var down = Math.round(num(params.direction, 0)) === 1;
        var perStep = Math.round(num(params.colour, 0)) === 1;
        var C = MATRIX.colours(palettes, [{ r: 255, g: 255, b: 255 }]);

        // The step the climb is on now (0 the first), and how lit step j is.
        var at;
        if (pattern === 2) {
            var span = Math.max(1, 2 * L - 2);
            var s = Math.floor(u * span);
            at = s < L ? s : span - s;
        } else if (pattern === 1) {
            at = Math.floor(u * (L + 1)) - 1;           // -1: none yet
        } else {
            at = Math.floor(u * (L + tail));
        }
        function lit(j) {
            if (pattern === 1) return j <= at ? 1 : 0;
            if (j === at) return 1;
            if (pattern === 0 && j < at && at - j <= tail) return 1 - (at - j) / (tail + 1);
            return 0;
        }

        return fixtures.map(function(f, k) {
            var j = place[key[k]];
            if (down) j = L - 1 - j;
            var lvl = lit(j);
            var colour = perStep ? MATRIX.pick(C, j) : C[0];
            return MATRIX.out(f, cv, colour, lvl, j === at ? lvl : 0, params);
        });
    };

    return effect;
})()
