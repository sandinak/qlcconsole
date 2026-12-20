/*
  QLC+ Effect Script: Mirror Ball
  The lights on the set show what a turning mirror ball would throw onto
  it: spots of light that sweep across the step faces and risers, the
  fences, the towers' bars and the washes as one picture, because each
  head is lit by where it really stands (the 2D plan and its height, each
  pixel of a pixel bar by its own place), seen from the ball.

  The ball hangs in front of the stage (out in the house), over it, or
  upstage, above the highest light. Its spots are fixed on the ball: rows
  of them round its turning axis, like the rows of mirror tiles, each a
  little out of line and some missing (Spots). As the ball turns, every
  spot moves along its row, so a spot slides across the step bar it lands
  on, off its end and onto the next light along: the sweep is coherent
  across the whole set. Direction says which way: Stage Left or Stage
  Right turns the ball on an upright axis (the spots run across the set),
  Up or Down on a level one (they run up or down it).

  Colours: the look's first colour is the spots (white without one), its
  second the background (Background sets how bright, deep blue without
  one), its third a second spot colour (Spot Colours: Two Colours). Spot
  Colours: Rainbow gives each spot its own hue.

  Pure & testable: driven by inputs._time; the pattern from a seeded hash,
  never Math.random, so the same time and seed give the same frame. What
  doesn't change as the ball turns (each head's place seen from it) is
  kept in state until the heads, where they stand, or the ball change.
*/
(function() {
    var effect = new Object;
    effect.apiVersion  = 1;
    effect.version     = 1;
    effect.name        = "Mirror Ball";
    effect.description = "Spots of a turning mirror ball sweep across the set, lighting each light where it stands";
    effect.author      = "qlcconsole";
    effect.requires    = ["spread"];
    effect.floorPlace  = true;      // fixture.floorX / floorY / floorZ, inputs._floorBox
    effect.notes = "The lights on the set show what a turning mirror ball would throw onto it: spots sweep across the step faces and risers, the fences, the towers' bars and the washes as one picture, because each light (each pixel of a pixel bar) is lit by where it really stands, seen from the ball. Needs the rig placed in the 2D plan, with heights. Colours: the look's first colour is the spots (white without one), its second the background (deep blue without one), its third the second spot colour. Ball At: where the ball hangs (in front of the stage, over it, or upstage), above the highest light. Direction: which way the spots run (Stage Left or Right across the set, Up or Down it; with the ball over the stage, Up runs upstage). Speed: the ball's turns a minute. Spot Size: how big a spot is, in degrees as seen from the ball. Spots: how many of the ball's mirrors catch the light. Softness: how soft a spot's edge is. Twinkle: spots flicker as the mirrors catch the light. Background: how bright the colour behind the spots is (0 = black). Spot Colours: one colour, two (the first and third), or a rainbow. Seed: a different seed is a different ball.";
    effect.fixtureTypes = [
        "rgb", "rgbw", "rgba", "rgbwa", "rgbwauv",
        "wash", "color", "colorwheel", "dimmer",
        "moving", "mover", "movers"
    ];

    effect.inputs = [];
    effect.palettes = [];

    effect.parameters = [
        { name: "ballAt",    label: "Ball At", description: "Where the ball hangs, above the highest light: in front of the stage (out in the house), over the middle of it, or upstage of it",
          defaultValue: 0, values: ["In Front", "Overhead", "Upstage"] },
        { name: "direction", label: "Direction", description: "Which way the spots run: across the set (Stage Left, Stage Right) or up and down it (with the ball overhead, Up runs upstage)",
          defaultValue: 0, values: ["Stage Left", "Stage Right", "Up", "Down"] },
        { name: "speed",     label: "Speed", description: "How fast the ball turns, in turns a minute (0 holds it still)",
          type: "float", min: 0, max: 30, defaultValue: 2 },
        { name: "size",      label: "Spot Size", description: "How big a spot is, in degrees as seen from the ball",
          type: "float", min: 1, max: 30, defaultValue: 4 },
        { name: "density",   label: "Spots", description: "How many of the ball's mirrors catch the light (1 = every one)",
          type: "float", min: 0.05, max: 1, defaultValue: 0.75 },
        { name: "softness",  label: "Softness", description: "How soft a spot's edge is: 0 hard, 1 a glow that fades to its middle",
          type: "float", min: 0, max: 1, defaultValue: 0.35 },
        { name: "twinkle",   label: "Twinkle", description: "How much the spots flicker as the mirrors catch the light",
          type: "float", min: 0, max: 1, defaultValue: 0.3 },
        { name: "background", label: "Background", description: "How bright the colour behind the spots is (the look's second colour; 0 = black)",
          type: "float", min: 0, max: 1, defaultValue: 0.15 },
        { name: "colours",   label: "Spot Colours", description: "One colour (the look's first), two (its first and third, spot by spot), or each spot its own hue",
          defaultValue: 0, values: ["One Colour", "Two Colours", "Rainbow"] },
        { name: "seed",      label: "Seed", description: "Which ball: the same seed is the same pattern of spots every run",
          type: "float", min: 1, max: 999, defaultValue: 1 }
    ];

    var DEG = Math.PI / 180;
    var TWO_PI = 2 * Math.PI;
    var SPOT = { r: 255, g: 255, b: 255 };
    var BACK = { r: 10, g: 20, b: 120 };
    /** Spot spacing over spot size: rows of mirrors this far apart. */
    var PITCH = 2.2;

    var num = SPREAD.num;
    /** A repeatable 0..1 for (@p a, @p b). */
    function hash(a, b) {
        var s = Math.sin(a * 127.1 + b * 311.7) * 43758.5453;
        return s - Math.floor(s);
    }
    function hue(h) {
        var k = function(n) {
            var x = (n + h * 6) % 6;
            return Math.round(255 * Math.max(0, Math.min(1, Math.min(x, 4 - x))));
        };
        return { r: k(5), g: k(3), b: k(1) };
    }

    /** Where the ball hangs, from the heads' extent (metres): in front of
     *  the stage, over it, or upstage, a little above the highest light. */
    function ballPlace(box, at) {
        var cx = (box.x0 + box.x1) / 2, cy = (box.y0 + box.y1) / 2;
        var w = Math.max(1, box.x1 - box.x0), d = Math.max(1, box.y1 - box.y0);
        var top = num(box.z1, 0);
        var lift = Math.max(2, 0.25 * w);
        if (at === 1)
            return { x: cx, y: cy, z: top + lift };
        var off = Math.max(4, 0.5 * w, d);
        if (at === 2)
            return { x: cx, y: box.y0 - off, z: top + lift };
        return { x: cx, y: box.y1 + off, z: top + lift };
    }

    /** The ball's turning axis and which way it turns, for @p dir as the
     *  Direction lists them, so the spots run that way on the set as the
     *  house sees it (+X stage left, +Y downstage, +Z up). */
    function spin(dir, at) {
        // Stage Left with the ball in front: anticlockwise seen from
        // above (a spot on the set upstage of it runs to +X). Upstage or
        // overhead, the set (its downstage faces) is the other side.
        var across = at === 0 ? 1 : -1;
        if (dir === 0) return { axis: 2, sign: across };
        if (dir === 1) return { axis: 2, sign: -across };
        // Up about +X: from in front a turn of +1 runs the set down; from
        // upstage, up; overhead, downstage (Up is upstage).
        var up = at === 2 ? 1 : -1;
        return { axis: 0, sign: dir === 2 ? up : -up };
    }

    /** Each head seen from the ball: its latitude (about the turning
     *  axis, which the turn never changes) and its longitude before the
     *  turn, radians. Heads with no place sit with the first that has one
     *  (or straight below). Kept in state until they or the ball change. */
    function seen(fixtures, inputs, at, dir, state) {
        var n = fixtures.length, built = inputs._placesBuilt, box = inputs._floorBox;
        var c = state ? state._ball : undefined;
        if (c !== undefined && c.built === built && c.n === n && c.at === at && c.dir === dir && built !== undefined)
            return c;
        var b = box !== undefined ? box : { x0: 0, x1: 0, y0: 0, y1: 0, z0: 0, z1: 0 };
        var ball = ballPlace(b, at), sp = spin(dir, at);
        var lat = new Float64Array(n), lon = new Float64Array(n), cosLat = new Float64Array(n);
        var relay = new Int8Array(n);
        for (var i = 0; i < n; i++) {
            var f = fixtures[i];
            relay[i] = f.switches ? 1 : 0;
            var dx = num(f.floorX, ball.x) - ball.x;
            var dy = num(f.floorY, ball.y) - ball.y;
            var dz = num(f.floorZ, 0) - ball.z;
            var len = Math.sqrt(dx * dx + dy * dy + dz * dz);
            if (!(len > 1e-9)) { dx = 0; dy = 0; dz = -1; len = 1; }
            dx /= len; dy /= len; dz /= len;
            if (sp.axis === 2) {
                lat[i] = Math.asin(Math.max(-1, Math.min(1, dz)));
                lon[i] = Math.atan2(dy, dx);
            } else {
                lat[i] = Math.asin(Math.max(-1, Math.min(1, dx)));
                lon[i] = Math.atan2(dz, dy);
            }
            cosLat[i] = Math.cos(lat[i]);
        }
        c = { built: built, n: n, at: at, dir: dir, sign: sp.sign, lat: lat, lon: lon, cosLat: cosLat, relay: relay };
        if (state && built !== undefined)
            state._ball = c;
        return c;
    }

    /** The ball's mirrors that catch the light: rows round the turning
     *  axis, each spot a little out of line, some missing (@p dens), for
     *  spots @p size radians across. Per row: how many places round it
     *  (cnt) and, for each, the spot's latitude and longitude, or NaN
     *  where its mirror misses. Kept in state until the ball changes. */
    function mirrors(size, dens, seed, state) {
        var c = state ? state._mirrors : undefined;
        if (c !== undefined && c.size === size && c.dens === dens && c.seed === seed)
            return c;
        var cell = size * PITCH;
        var rows = Math.max(1, Math.round(Math.PI / cell));
        var rowH = Math.PI / rows;
        var cnt = new Int32Array(rows), base = new Int32Array(rows), total = 0;
        for (var j = 0; j < rows; j++) {
            var rowLat = -Math.PI / 2 + (j + 0.5) * rowH;
            cnt[j] = Math.max(1, Math.round(TWO_PI * Math.cos(rowLat) / cell));
            base[j] = total;
            total += cnt[j];
        }
        var sLat = new Float64Array(total), sLon = new Float64Array(total);
        var rate = new Float64Array(total), tint = new Float64Array(total);
        for (j = 0; j < rows; j++) {
            var w = TWO_PI / cnt[j];
            rowLat = -Math.PI / 2 + (j + 0.5) * rowH;
            for (var k = 0; k < cnt[j]; k++) {
                var s = base[j] + k;
                if (hash(j * 7.13 + seed, k + seed * 3.7) >= dens) {
                    sLat[s] = NaN;                       // a mirror that misses
                    continue;
                }
                sLat[s] = rowLat + (hash(j + seed * 1.3, k * 1.9) - 0.5) * rowH * 0.5;
                sLon[s] = (k + 0.5 + (hash(k * 2.3 + seed, j * 0.7) - 0.5) * 0.5) * w;
                rate[s] = hash(k + seed, j * 3.1);
                tint[s] = hash(k * 1.7 + seed * 0.37, j * 1.31 + seed);
            }
        }
        c = { size: size, dens: dens, seed: seed, rows: rows, rowH: rowH,
              cnt: cnt, base: base, sLat: sLat, sLon: sLon, rate: rate, tint: tint,
              flick: new Float64Array(total), flickAt: NaN };
        if (state)
            state._mirrors = c;
        return c;
    }

    /** Which of the ball's rows can reach each head (a spot's latitude
     *  within its radius of the head's): at most two, -1 for none; the
     *  rest are never looked at. Kept until the heads or the ball change. */
    function reach(S, M, rad, state) {
        var c = state ? state._reach : undefined;
        if (c !== undefined && c.S === S && c.M === M && c.rad === rad)
            return c;
        var n = S.lat.length, rowA = new Int32Array(n), rowB = new Int32Array(n);
        var rows = M.rows, rowH = M.rowH, slack = rowH * 0.25 + rad;
        for (var i = 0; i < n; i++) {
            var la = S.lat[i], r0 = Math.floor((la + Math.PI / 2) / rowH);
            rowA[i] = -1; rowB[i] = -1;
            for (var rj = r0 - 1; rj <= r0 + 1; rj++) {
                if (rj < 0 || rj >= rows) continue;
                if (Math.abs(la - (-Math.PI / 2 + (rj + 0.5) * rowH)) >= slack) continue;
                if (rowA[i] < 0) rowA[i] = rj; else rowB[i] = rj;
            }
        }
        c = { S: S, M: M, rad: rad, rowA: rowA, rowB: rowB };
        if (state)
            state._reach = c;
        return c;
    }

    /** What each head shows between the spots: the background (or dark),
     *  one answer a kind of head, shared (read only). Kept until the heads
     *  or the background change. */
    function between(fixtures, S, bg, lvl, spot, state) {
        var c = state ? state._between : undefined;
        if (c !== undefined && c.S === S && c.r === bg.r && c.g === bg.g && c.b === bg.b
            && c.lvl === lvl && c.sr === spot.r && c.sg === spot.g && c.sb === spot.b)
            return c.out;
        var n = fixtures.length, out = new Array(n), kinds = {};
        var r = bg.r * lvl, g = bg.g * lvl, b = bg.b * lvl;
        var m = r > g ? (r > b ? r : b) : (g > b ? g : b);
        var col = m > 0.5 ? { r: Math.round(r * 255 / m), g: Math.round(g * 255 / m), b: Math.round(b * 255 / m) } : spot;
        for (var i = 0; i < n; i++) {
            var f = fixtures[i];
            if (f.switches) { out[i] = {}; continue; }
            var key = (f.heads > 1 ? 1 : 0) + "," + f.headRGB + "," + f.headWhite + "," + f.hasDimmer
                      + "," + f.hasColorWheel + "," + f.hasRGB;
            var o = kinds[key];
            if (o === undefined)
                o = kinds[key] = SPREAD.light(f, col, m > 0.5 ? m / 255 : 0, false, m > 0.5 ? bg : spot);
            out[i] = o;
        }
        if (state)
            state._between = { S: S, r: bg.r, g: bg.g, b: bg.b, lvl: lvl,
                               sr: spot.r, sg: spot.g, sb: spot.b, out: out };
        return out;
    }

    effect.tick = function(fixtures, inputs, palettes, params, state) {
        var n = fixtures.length;
        if (n === 0) return [];
        var t      = num(inputs._time, 0);
        var at     = Math.max(0, Math.min(2, Math.round(num(params.ballAt, 0))));
        var dir    = Math.max(0, Math.min(3, Math.round(num(params.direction, 0))));
        var rpm    = Math.max(0, num(params.speed, 2));
        var size   = Math.max(0.5, num(params.size, 4)) * DEG;
        var dens   = Math.max(0, Math.min(1, num(params.density, 0.75)));
        var soft   = Math.max(0, Math.min(1, num(params.softness, 0.35)));
        var twk    = Math.max(0, Math.min(1, num(params.twinkle, 0.3)));
        var bgLvl  = Math.max(0, Math.min(1, num(params.background, 0.15)));
        var mode   = Math.round(num(params.colours, 0));
        var seed   = Math.floor(num(params.seed, 1));

        var L  = (palettes.look && palettes.look.colors) ? palettes.look.colors : [];
        var c1 = (L[0] && L[0].r !== undefined) ? L[0] : SPOT;
        var bg = (L[1] && L[1].r !== undefined) ? L[1] : BACK;
        var c3 = (L[2] && L[2].r !== undefined) ? L[2] : bg;
        // The effect's own Dimmer look (one under it), applied here: a
        // script that takes the look's colours takes that too.
        var own = (palettes.look && palettes.look.ownDimmer !== undefined)
                  ? Math.max(0, Math.min(1, palettes.look.ownDimmer)) : 1;

        var S = seen(fixtures, inputs, at, dir, state);
        var M = mirrors(size, dens, seed, state);
        var rad = size / 2, rad2 = rad * rad;
        var Rc = reach(S, M, rad, state);
        var back = between(fixtures, S, bg, bgLvl * own, c1, state);
        var turn = S.sign * TWO_PI * rpm / 60 * t;      // radians the ball has turned
        var core = rad * (1 - soft);                    // full inside this, fading to rad
        var cnt = M.cnt, base = M.base, sLat = M.sLat, sLon = M.sLon;
        if (twk > 0 && M.flickAt !== t) {
            // Each mirror catches the light at its own rate.
            var fl = M.flick, rate = M.rate;
            for (var s = 0; s < fl.length; s++) {
                var w0 = 0.5 + 0.5 * Math.sin(t * (4 + 9 * rate[s]) + rate[s] * TWO_PI);
                fl[s] = 1 - twk * w0 * w0;
            }
            M.flickAt = t;
        }

        var bgR = bg.r * bgLvl, bgG = bg.g * bgLvl, bgB = bg.b * bgLvl;
        var out = new Array(n);
        var lat = S.lat, lon = S.lon, cosLat = S.cosLat, rowA = Rc.rowA, rowB = Rc.rowB;
        var PI = Math.PI;

        for (var i = 0; i < n; i++) {
            var rj = rowA[i];
            if (rj < 0 || S.relay[i] === 1) { out[i] = back[i]; continue; }
            var la = lat[i], cl = cosLat[i];
            var lo = lon[i] - turn;
            lo -= TWO_PI * Math.floor(lo / TWO_PI);
            var bestD2 = rad2, best = -1;
            // The row's place the head is in and the nearer of its two
            // neighbours: a spot is never more than a place across.
            for (var pass = 0; pass < 2; pass++) {
                if (pass === 1) { rj = rowB[i]; if (rj < 0) break; }
                var cn = cnt[rj], w = TWO_PI / cn, b0 = base[rj];
                var x = lo / w, k0 = Math.floor(x);
                var k1 = x - k0 < 0.5 ? k0 - 1 : k0 + 1;
                for (var q = 0; q < 2; q++) {
                    var k = q === 0 ? k0 : k1;
                    if (k < 0) k += cn; else if (k >= cn) k -= cn;
                    var sp = b0 + k;
                    var ey = la - sLat[sp];
                    if (!(ey * ey < bestD2)) continue;         // missing (NaN) or too far
                    var dLon = lo - sLon[sp];
                    if (dLon > PI) dLon -= TWO_PI; else if (dLon < -PI) dLon += TWO_PI;
                    var ex = dLon * cl;
                    var d2 = ex * ex + ey * ey;
                    if (d2 < bestD2) { bestD2 = d2; best = sp; }
                }
            }
            if (best < 0) { out[i] = back[i]; continue; }
            var d = Math.sqrt(bestD2);
            var v = d <= core ? 1 : 1 - (d - core) / (rad - core);
            v = v * v * (3 - 2 * v);
            if (twk > 0)
                v *= M.flick[best];
            var c = c1;
            if (mode === 1)
                c = M.tint[best] < 0.5 ? c1 : c3;
            else if (mode === 2)
                c = hue(M.tint[best]);
            var r = (bgR + (c.r - bgR) * v) * own, g = (bgG + (c.g - bgG) * v) * own, b = (bgB + (c.b - bgB) * v) * own;
            var m = r > g ? (r > b ? r : b) : (g > b ? g : b);
            if (m <= 0.5) { out[i] = back[i]; continue; }
            out[i] = SPREAD.light(fixtures[i], { r: Math.round(r * 255 / m), g: Math.round(g * 255 / m), b: Math.round(b * 255 / m) },
                                  m / 255, false, c);
        }
        return out;
    };

    return effect;
})()
