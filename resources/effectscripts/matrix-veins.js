/*
  QLC+ Effect Script: Matrix Veins
  Glowing veins of lightning rising slowly through the pixels, like the
  crackling video walls behind a rock show: a near layer of big, bright
  veins with white-hot cores over a far layer of smaller, dimmer ones that
  rise more slowly (the depth), both swaying as they climb, on a haze of
  the look's second colour.

  The veins are the borders between jittered points, one a cell (so they
  run between forks and meet three at a time, like cracks or lightning),
  made jagged by a fine wander and lit only in stretches, so they read as
  loose branching strands rather than a net, and never run out.

  Pure & testable: driven by inputs._time; noise from a hash, not
  Math.random.
*/
(function() {
    var effect = new Object;
    effect.apiVersion  = 1;
    effect.name        = "Matrix Veins";
    effect.description = "Lightning veins rise slowly, near and far, swaying as they climb";
    effect.author      = "qlcconsole";
    effect.requires    = ["matrix"];
    effect.fixtureTypes = ["matrix", "rgb", "dimmer"];
    effect.notes = "Veins of lightning rise slowly up the pixels: a near layer of big, bright veins over a far layer of smaller, dimmer ones that rise more slowly, so the picture has depth; both sway as they climb, and the near veins come and go so some are in front and some only behind. Colours: the look's first colour is the near veins, its second the haze behind them, its third the far veins (between the two without one); hot pink on red without any. Speed: how fast they climb and sway (per beat on a speed master; minus runs them the other way). Direction: which way they climb -- up, down, left, right, or up on a slant. Pattern: 0 gives this effect its own veins, unlike any other use of it (each look's effect is its own); a number from 1 to 999 picks a pattern, the same number the same veins (to match two looks). Size: how big the near veins' shapes are, in pixels (the far ones are half). Width: how thick the near veins are, in pixels. Sway: how much they undulate as they climb. Far veins: how bright the far layer is (0 = the near veins only). Haze: how bright the colour behind them is (0 = black). The accent is the veins' white-hot core. Scope: one picture across the whole canvas, or one in each box; Each box, staggered: each box a moment behind the last.";

    effect.parameters = [
        { name: "speed",   description: "How fast they climb and sway (per beat on a speed master; minus runs them the other way)", min: -3, max: 3, defaultValue: 0.5 },
        { name: "direction", label: "Direction", description: "Which way they climb", defaultValue: 0,
          values: ["Up", "Down", "Left", "Right", "Up and left", "Up and right"] },
        { name: "pattern", label: "Pattern", description: "0: this effect's own pattern, unlike any other; 1-999: a pattern you pick (the same number, the same veins)", type: "float", min: 0, max: 999, defaultValue: 0 },
        { name: "size",    label: "Size", description: "How big the near veins' shapes are (pixels)", min: 3, max: 40, defaultValue: 10 },
        { name: "width",   label: "Width", description: "How thick the near veins are (pixels)", min: 0.3, max: 4, defaultValue: 1.2 },
        { name: "sway",    label: "Sway", description: "How much they undulate as they climb", min: 0, max: 1, defaultValue: 0.5 },
        { name: "depth",   label: "Far veins", description: "How bright the far layer is (0 = near veins only)", min: 0, max: 1, defaultValue: 0.5 },
        { name: "haze",    label: "Haze", description: "How bright the colour behind the veins is (0 = black)", min: 0, max: 1, defaultValue: 0.45 },
        { name: "scope",   label: "Scope", description: "One picture across the canvas, or one in each box", defaultValue: 0, values: MATRIX.SCOPES }
    ].concat(MATRIX.staggerParams(), MATRIX.whiteParams(0));

    // Hot pink veins on a red haze: the look with no colours of its own.
    var DEFAULTS = [{ r: 255, g: 30, b: 150 }, { r: 255, g: 24, b: 0 }];
    // The Direction setting's ways, as the way the picture moves on screen.
    var D = Math.SQRT1_2;
    var DIRECTIONS = [[0, -1], [0, 1], [-1, 0], [1, 0], [-D, -D], [D, -D]];

    // A fixed shuffle of 0..255 (twice over, so an index can run past
    // the end) and a value for each: the noise's lattice, the same on
    // every load. A table, not a hash a point: this runs a few times for
    // every pixel.
    var PERM = new Array(512), VAL = new Array(256), VAL2 = new Array(256);
    (function() {
        var seed = 1234567, i;
        function next() { seed = (seed * 1103515245 + 12345) % 2147483648; return seed / 2147483648; }
        for (i = 0; i < 256; i++) { PERM[i] = i; VAL[i] = next(); VAL2[i] = next(); }
        for (i = 255; i > 0; i--) {
            var j = Math.floor(next() * (i + 1)), t = PERM[i];
            PERM[i] = PERM[j]; PERM[j] = t;
        }
        for (i = 0; i < 256; i++) PERM[i + 256] = PERM[i];
    })();
    /** A repeatable 0..1 for the lattice point (@p xi, @p yi) of field @p s. */
    function lattice(xi, yi, s) {
        return VAL[PERM[(xi & 255) + PERM[((yi + s * 59) & 255)]]];
    }
    /** Smooth noise 0..1 at (@p x, @p y) of field @p s. */
    function noise(x, y, s) {
        var xi = Math.floor(x), yi = Math.floor(y), xf = x - xi, yf = y - yi;
        var a = lattice(xi, yi, s), b = lattice(xi + 1, yi, s);
        var c = lattice(xi, yi + 1, s), d = lattice(xi + 1, yi + 1, s);
        var u = xf * xf * (3 - 2 * xf), v = yf * yf * (3 - 2 * yf);
        return a + (b - a) * u + (c - a) * v + (a - b - c + d) * u * v;
    }

    /** One layer of veins as it stands this tick: @p s pixels a cell,
     *  risen @p rise cells, swaying @p sway at clock @p tt; @p jagged makes
     *  them zig-zag (the near layer). The sway moves a row sideways and
     *  a column up or down, so it is worked out once a row and once a
     *  column, not once a pixel. */
    function Layer(s, rise, tt, sway, jagged, seed, ox, oy) {
        this.s = s; this.rise = rise; this.tt = tt; this.sway = sway;
        this.jagged = jagged; this.seed = seed; this.ox = ox; this.oy = oy;
        this.rows = {}; this.cols = {};
    }
    /** How far (pixels) the point @p x across, @p y along the way they
     *  climb is from the layer's nearest vein, so a vein is as thick on a
     *  big cell as on a small one. (@p ox, @p oy: where in the endless
     *  field this pattern is.) */
    Layer.prototype.distance = function(x, y) {
        var s = this.s, sw = this.sway, tt = this.tt, seed = this.seed;
        var dx = this.rows[y];
        if (dx === undefined) {
            var y0 = y / s + this.rise;
            // A quicker wave up the veins and a longer one, so they bend
            // this way and that as they climb.
            dx = this.rows[y] = sw * (0.3 * Math.sin(y0 * 1.9 + tt * 0.8 + seed)
                                    + 0.25 * Math.sin(y0 * 0.7 - tt * 0.5 + seed * 2));
        }
        var dy = this.cols[x];
        if (dy === undefined)
            dy = this.cols[x] = sw * 0.15 * Math.sin(x / s * 1.6 - tt * 0.6 + seed);
        var X = x / s + dx + this.ox, Y = y / s + this.rise + dy + this.oy;
        if (this.jagged) {
            // Jagged: a finer wander so the straight runs between forks
            // zig-zag like lightning.
            var j = 0.35;
            X += j * (noise(X * 4.5, Y * 4.5, seed + 17) - 0.5);
            Y += j * (noise(X * 4.5 + 5.2, Y * 4.5 + 1.3, seed + 23) - 0.5);
        }
        return crack(X, Y, seed) * s;
    };

    /** How far (in cells) (@p x, @p y) is from the nearest crack of field
     *  @p seed: a point jittered in every cell, the cracks the lines half
     *  way between neighbouring points (the borders of their regions), so
     *  they run straight between forks and meet three at a time, like
     *  cracks or lightning: the distance to the border between the two
     *  nearest points. */
    function crack(x, y, seed) {
        var xi = Math.floor(x), yi = Math.floor(y);
        var d1 = 1e9, d2 = 1e9, ax = 0, ay = 0, bx = 0, by = 0;
        for (var j = -1; j <= 1; j++) {
            for (var i = -1; i <= 1; i++) {
                var cx = xi + i, cy = yi + j;
                var k = PERM[(cx & 255) + PERM[(cy + seed * 59) & 255]];
                var px = cx + 0.1 + 0.8 * VAL[k], py = cy + 0.1 + 0.8 * VAL2[k];
                var dx = px - x, dy = py - y, dd = dx * dx + dy * dy;
                if (dd < d1) { d2 = d1; bx = ax; by = ay; d1 = dd; ax = px; ay = py; }
                else if (dd < d2) { d2 = dd; bx = px; by = py; }
            }
        }
        var ex = bx - ax, ey = by - ay;
        var len = Math.sqrt(ex * ex + ey * ey);
        return len > 0 ? (d2 - d1) / (2 * len) : 0;
    }

    effect.tick = function(fixtures, inputs, palettes, params, state, data) {
        if (fixtures.length === 0) return [];
        var cv = MATRIX.canvas(fixtures);
        return MATRIX.scoped(cv, fixtures, inputs, params, state,
                             MATRIX.cycle(1, MATRIX.num(params.speed, 0.5)),
                             function(fixtures, inputs) {
            var num = MATRIX.num, clamp = MATRIX.clamp, cover = MATRIX.cover;
            var tt = num(inputs._time, 0) * num(params.speed, 0.5);
            // Which way they climb: the screen's (dx, dy) for the way the
            // picture moves; each pixel is then u across that and v along it.
            var dir = DIRECTIONS[clamp(Math.round(num(params.direction, 0)), 0, DIRECTIONS.length - 1)];
            var ddx = dir[0], ddy = dir[1];
            // The pattern: one of the field's places, picked by Pattern, or
            // with Pattern 0 by the effect itself (the host's _seed, one a
            // look's effect), so every use of it looks its own.
            var pat = Math.round(num(params.pattern, 0));
            if (pat <= 0) pat = 1000 + Math.round(num(inputs._seed, 0));
            var hash = MATRIX.hash;
            var size = Math.max(3, num(params.size, 10));
            var w = clamp(num(params.width, 1.2), 0.3, 4);
            var sway = clamp(num(params.sway, 0.5), 0, 1);
            var depth = clamp(num(params.depth, 0.5), 0, 1);
            var haze = clamp(num(params.haze, 0.45), 0, 1);
            var perBox = MATRIX.perBox(params, 0);
            var L = MATRIX.colours(palettes, DEFAULTS);
            var near = L[0];
            var behind = L.length > 1 ? L[1] : DEFAULTS[1];
            var far = L.length > 2 ? L[2] : MATRIX.mix(near, behind, 0.35);
            // The near veins climb a cell every ~3 s at speed 1; the far
            // ones are half the size and rise more slowly (the depth).
            var nearL = new Layer(size, tt * 0.35, tt, sway, true, 1, 256 * hash(pat, 1, 3), 256 * hash(pat, 2, 3));
            var farL = depth > 0 ? new Layer(size * 0.5, tt * 0.3, tt * 0.8, sway * 0.6, false, 5,
                                             256 * hash(pat, 3, 3), 256 * hash(pat, 4, 3)) : null;
            var lx = 256 * hash(pat, 5, 3), ly = 256 * hash(pat, 6, 3);
            var fx = 256 * hash(pat, 7, 3), fy = 256 * hash(pat, 8, 3);
            var fw = w * 0.7, big = size * 3, seg = size * 1.3, fseg = size * 0.8, hazeRows = {};

            return fixtures.map(function(f) {
                var p = MATRIX.point(f, cv, perBox);
                var x = p.x * (-ddy) + p.y * ddx, y = -(p.x * ddx + p.y * ddy);
                var d = nearL.distance(x, y);
                // The near veins are lit only in stretches, which rise
                // with them while the veins sway through them: stretches
                // come and go -- some veins in front, some only behind --
                // and a broken vein ends like a branch, not a closed net.
                var lit = MATRIX.smooth(0.32, 0.62, noise(x / seg + lx, (y + nearL.rise * size) / seg + ly, 9));
                var glow = d < w * 3 ? 1 - d / (w * 3) : 0;
                var nv = lit * Math.max(cover(d, w), 0.5 * glow * glow);
                var acc = 0.9 * lit * cover(d, w * 0.4);
                var fv = 0;
                if (farL !== null) {
                    var e = farL.distance(x + 37, y);
                    // Far stretches come and go too, so the far layer is
                    // loose strands, not a net.
                    var flit = MATRIX.smooth(0.4, 0.68, noise(x / fseg + fx, (y + farL.rise * farL.s) / fseg + fy, 21));
                    fv = depth * 0.8 * flit * cover(e, fw);
                    acc += 0.2 * depth * flit * cover(e, fw * 0.35);
                }
                // The haze breathes a little, in bands that rise.
                var hz = hazeRows[y];
                if (hz === undefined)
                    hz = hazeRows[y] = haze * (0.6 + 0.4 * noise(tt * 0.1, y / big + tt * 0.3, 13));
                var r = behind.r * hz, g = behind.g * hz, b = behind.b * hz;
                r += (far.r - r) * fv; g += (far.g - g) * fv; b += (far.b - b) * fv;
                r += (near.r - r) * nv; g += (near.g - g) * nv; b += (near.b - b) * nv;
                var m = r > g ? (r > b ? r : b) : (g > b ? g : b);
                if (m <= 0.5)
                    return MATRIX.out(f, cv, near, 0, acc, params);
                return MATRIX.out(f, cv, { r: r * 255 / m, g: g * 255 / m, b: b * 255 / m }, m / 255, acc, params);
            });
        });
    };

    return effect;
})()
