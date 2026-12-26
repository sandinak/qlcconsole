/*
  QLC+ Effect Script: Matrix Zips
  The hybrid-strobe looks of a big tour's strobe rails, on pixels: a hard
  white flash zips along the pixels with a tail dying behind it, or the
  whole run hits and decays -- a bright core (the tube) over a softer
  colour that lingers (the plate).

  Pure & testable: driven by the beat clock / inputs._time; random choices
  from a hash, not Math.random.
*/
(function() {
    var effect = new Object;
    effect.apiVersion  = 1;
    effect.name        = "Matrix Zips";
    effect.description = "Strobe flashes zip along the pixels and die away in a tail, or the whole run hits and fades";
    effect.author      = "qlcconsole";
    effect.requires    = ["matrix"];
    effect.fixtureTypes = ["matrix", "rgb", "dimmer"];
    effect.runSteps    = MATRIX.runSteps();   // Once is one zip
    effect.notes = "A strobe hit on every step -- on the beat (Division: how often) or free at Speed hits a second -- that zips along the pixels with a tail fading behind it. Pattern: one way (Direction), back and forth (the way turns each step), out from the middle, in to the middle, a burst (everything hits at once and fades), or random zips (each strip or box its own way, a little early or late). Zip time: how much of a step the zip takes to cross; the rest of the step is dark. Width: the bright core in pixels. Tail: how long the tail is, as a part of the run. Colour: white; the look's colours (one a step); or the look's colours with a white core -- the core hits white on the white pixels (or on the RGB ones where there are none) while the colour lingers in the tail, the way a hybrid strobe's tube flashes over its plate. Scope: one zip across the whole canvas, or one in each box; Each box, staggered: each box's zip a little behind the last.";

    effect.parameters = [
        { name: "timing",    label: "Timing", description: "Hit on the beat, or free at Speed", defaultValue: 0, values: MATRIX.TIMINGS },
        { name: "division",  description: "On the beat: how often it hits", defaultValue: 2, values: MATRIX.DIVISIONS },
        { name: "speed",     description: "Free: hits a second (per beat on a speed master)", min: 0.25, max: 12, defaultValue: 2 },
        { name: "pattern",   description: "How the flash moves", defaultValue: 0,
          values: ["One way", "Back and forth", "Out from the middle", "In to the middle", "Burst", "Random zips"] },
        { name: "direction", description: "Which way it zips", defaultValue: 0,
          values: ["Left to right", "Right to left", "Upward", "Downward"] },
        { name: "travel",    label: "Zip time", description: "How much of a step the zip takes to cross", min: 0.1, max: 1, defaultValue: 0.5 },
        { name: "width",     description: "The bright core (pixels)", min: 0.5, max: 8, defaultValue: 2 },
        { name: "tail",      description: "How long the tail is (part of the run)", min: 0, max: 1, defaultValue: 0.35 },
        { name: "colour",    description: "Flash colour", defaultValue: 0,
          values: ["White", "Look colours", "Look colours, white core"] },
        { name: "scope",     label: "Scope", description: "One zip across the canvas, or one in each box", defaultValue: 0, values: MATRIX.SCOPES }
    ].concat(MATRIX.staggerParams(), MATRIX.whiteParams(0));

    var WHITE = { r: 255, g: 255, b: 255 };

    effect.tick = function(fixtures, inputs, palettes, params, state) {
        if (fixtures.length === 0) return [];
        var num = MATRIX.num;
        var cv = MATRIX.canvas(fixtures);
        var onBeat = Math.round(num(params.timing, 0)) === 0;
        var speed = num(params.speed, 2);
        var perBeat = MATRIX.perBeat(params.division);
        return MATRIX.scoped(cv, fixtures, inputs, params, state,
                             MATRIX.cycle(1, speed, perBeat),
                             function(fixtures, inputs) {
            var clk = MATRIX.clock(inputs, speed, onBeat, perBeat);
            var step = Math.floor(clk.pos), fr = clk.pos - step;
            var pattern = Math.round(num(params.pattern, 0));
            var dir = Math.round(num(params.direction, 0));
            var vertical = dir >= 2;
            var reverse = dir === 1 || dir === 2;       // right to left; upward (row 0 is the top)
            var travel = MATRIX.clamp(num(params.travel, 0.5), 0.05, 1);
            var width = Math.max(0.3, num(params.width, 2));
            var tail = MATRIX.clamp(num(params.tail, 0.35), 0, 1);
            var colourMode = Math.round(num(params.colour, 0));
            var perBox = MATRIX.perBox(params, 0);
            var C = MATRIX.colours(palettes, [WHITE]);

            // How lit a pixel @p d pixels behind the zip's front is: the core
            // (accent) and the core with its tail (level), on a run whose
            // tail is @p tailPx pixels.
            function zipAt(d, tailPx) {
                if (d < -0.5) return null;
                var core = MATRIX.cover(Math.abs(d - width / 2), width);
                var lvl = core;
                if (tailPx > 0 && d > width / 2) {
                    var t = 1 - (d - width / 2) / tailPx;
                    if (t > 0) lvl = Math.max(lvl, t * t * 0.85);
                }
                return { level: lvl, core: core };
            }

            return fixtures.map(function(f) {
                var p = MATRIX.point(f, cv, perBox);
                var b = p.box;
                var L = vertical ? p.h : p.w;
                var s = vertical ? p.y : p.x;
                var k = step, rev = reverse, start = 0;
                if (pattern === 1 && (step & 1)) rev = !rev;
                if (pattern === 5) {
                    // Each strip or box its own way, starting a little late.
                    var bi = b ? b.index : 0;
                    rev = MATRIX.hash(bi, step, 51) < 0.5;
                    start = MATRIX.hash(bi, step, 53) * (1 - travel) * 0.8;
                    k = step + bi;
                }
                var colour = colourMode === 0 ? WHITE : MATRIX.pick(C, k);
                var level = 0, core = 0;
                if (clk.off) return MATRIX.out(f, cv, colour, 0, 0, params);
                var q = (fr - start) / travel;            // 0..1 while it crosses
                if (pattern === 4) {
                    // Burst: everything hits; the core flashes, the tail fades.
                    if (q >= 0) {
                        core = q < 0.12 ? 1 : 0;
                        level = q < 1 ? Math.pow(1 - q, 2) : 0;
                        level = Math.max(level, core);
                    }
                } else if (q >= 0) {
                    var run = L, at = rev ? (L - 1 - s) : s;
                    if (pattern === 2 || pattern === 3) {
                        // Halves: from the middle out, or from the ends in.
                        var mid = (L - 1) / 2;
                        run = Math.ceil(L / 2);
                        at = pattern === 2 ? Math.abs(s - mid) : mid - Math.abs(s - mid);
                    }
                    var tailPx = tail * run;
                    // The front runs past the end far enough that the tail
                    // clears it before the step is out.
                    var front = q * (run + width + tailPx);
                    var z = zipAt(front - at, tailPx);
                    if (z) { level = z.level; core = z.core; }
                }
                var acc;
                if (colourMode === 0) acc = level;
                else if (colourMode === 2) acc = core;
                else acc = 0;
                return MATRIX.out(f, cv, colour, level, acc, params);
            });
        });
    };

    return effect;
})()
