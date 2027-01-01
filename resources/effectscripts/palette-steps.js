/*
  QLC+ Effect Script: Palette Steps
  Steps (or fades, or waves) through the look's colour palettes, in order:
  as many as are placed under the effect. Step Between in the Library and
  the command line's `step` make one (docs/design/G2_PALETTE_STEPS.md).

  Depth (UX-86): Use it = Step Between, nothing to set. Shape it = How,
  Step Time, Spread. Tune it (`tune: true`, behind the layer page's More
  fold) = Fade, Order, Direction.
*/
(function() {
    var effect = new Object;
    effect.apiVersion  = 2;
    effect.name        = "Palette Steps";
    effect.description = "Steps through the look's colour palettes, one after another";
    effect.tab         = "Color";
    effect.author      = "qlcconsole";
    effect.fixtureTypes = ["rgb", "rgbw", "moving"];
    // Each step is its palette, as the light shows it as a layer's Colour.
    effect.playsPalettes = true;
    effect.notes = "The colours are the palettes under the effect, in their order: any number of them. "
                 + "Step snaps from one to the next, Fade crossfades, Wave rolls them across the group "
                 + "as a moving gradient. Spread puts each light that many steps on from its neighbour "
                 + "(0: all together).";

    effect.parameters = [
        { name: "how", label: "How", description: "Step snaps from colour to colour; Fade crossfades; Wave rolls the colours across the group",
          values: ["Step", "Fade", "Wave"], defaultValue: 0 },
        { name: "stepTime", label: "Step Time", description: "Seconds on each colour", unit: "s",
          min: 0.05, max: 60, defaultValue: 1 },
        { name: "spread", label: "Spread", description: "How many steps each light is on from its neighbour (0: all together)",
          min: 0, max: 8, defaultValue: 1, activeWhen: [{ param: "how", not: [2] }] },
        { name: "fade", label: "Fade", description: "With Fade: how much of each step is the crossfade (1: the whole step, 0.5: hold half, fade half)",
          min: 0, max: 1, defaultValue: 1, tune: true, activeWhen: [{ param: "how", is: [1] }] },
        { name: "order", label: "Order", description: "The colours in their order, there and back again, or in a shuffled order that changes each round",
          values: ["As Placed", "Back and Forth", "Shuffle"], defaultValue: 0, tune: true },
        { name: "reverse", label: "Direction", description: "Forwards through the colours, or backwards",
          values: ["Forwards", "Backwards"], defaultValue: 0, tune: true }
    ];

    // A shuffle of 0..n-1 for round r: the same for the same round, so every
    // light (and every frame of that round) agrees.
    function shuffled(n, r) {
        var a = [];
        for (var i = 0; i < n; i++) a.push(i);
        var s = (r * 2654435761 + 1013904223) >>> 0;
        for (var k = n - 1; k > 0; k--) {
            s = (s * 1664525 + 1013904223) >>> 0;
            var j = s % (k + 1);
            var t = a[k]; a[k] = a[j]; a[j] = t;
        }
        return a;
    }

    // The colour index at step s (a whole number, any sign) of n colours.
    function indexAt(s, n, order) {
        if (n <= 1) return 0;
        if (order === 1) {                      // there and back: 0 1 2 1 0 1 2 ...
            var p = 2 * (n - 1);
            var m = ((s % p) + p) % p;
            return m < n ? m : p - m;
        }
        var i = ((s % n) + n) % n;
        if (order === 2 && n > 2) {
            // Never the same colour twice running across a new round.
            var r = Math.floor(s / n);
            var a = shuffled(n, r);
            if (a[0] === shuffled(n, r - 1)[n - 1]) { var t = a[0]; a[0] = a[1]; a[1] = t; }
            return a[i];
        }
        return i;
    }

    // Red, green, blue, and white, amber and UV on a light that has them.
    var EMITTERS = ["r", "g", "b", "w", "a", "uv"];

    function mix(a, b, f) {
        var c = {};
        for (var k = 0; k < EMITTERS.length; k++) {
            var e = EMITTERS[k];
            if (a[e] !== undefined && b[e] !== undefined)
                c[e] = Math.round(a[e] + (b[e] - a[e]) * f);
        }
        return c;
    }

    effect.tick = function(fixtures, inputs, palettes, params, state) {
        var t      = inputs._time !== undefined ? inputs._time : 0;
        var how    = params.how      !== undefined ? Math.round(params.how) : 0;
        var step   = params.stepTime !== undefined ? params.stepTime : 1;
        var spread = params.spread   !== undefined ? params.spread : 1;
        var fade   = params.fade     !== undefined ? params.fade : 1;
        var order  = params.order    !== undefined ? Math.round(params.order) : 0;
        var back   = params.reverse  !== undefined && Math.round(params.reverse) === 1;
        if (step < 0.05) step = 0.05;
        fade = Math.max(0, Math.min(1, fade));

        var colors = (palettes.look && palettes.look.colors) ? palettes.look.colors : [];
        if (colors.length === 0)
            colors = [{ r: 255, g: 255, b: 255 }];
        var count = fixtures.length;

        return fixtures.map(function(f, i) {
            // The colours as this light shows them; the plain ones without.
            var mine = f.look && f.look.length > 0 ? f.look : colors;
            var n = mine.length;
            // Where this light is along the steps: time, plus its offset.
            var offset = how === 2 ? (count > 1 ? i * n / count : 0) : i * spread;
            var pos = t / step + offset;
            var s = Math.floor(pos);
            var frac = pos - s;
            // Backwards: the same steps, counted down from the first colour.
            var at = back ? -s : s, then = back ? -(s + 1) : s + 1;
            var a = mine[indexAt(at, n, order)];
            var c = a;
            if (how === 1 && fade > 0) {
                // Hold, then crossfade to the next over the last part of the step.
                var start = 1 - fade;
                if (frac > start)
                    c = mix(a, mine[indexAt(then, n, order)], (frac - start) / fade);
            } else if (how === 2) {
                c = mix(a, mine[indexAt(then, n, order)], frac);
            }
            return c;
        });
    };

    return effect;
})()
