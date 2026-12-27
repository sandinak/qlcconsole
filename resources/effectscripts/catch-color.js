/*
  QLC+ Effect Script: Color Catch
  Catch's colour twin: a light that cannot point takes the colour of the
  moving beam that sweeps through its light, and goes back to the layer's
  over a trail. Two beams on it: their colours mixed, each by how much of
  the light it is in.

  What each head has caught, and in what colour, is the host's work (see
  catch.js). The level stays the layer's.
*/
(function() {
    var effect = new Object;
    effect.apiVersion  = 1;
    effect.name        = "Color Catch";
    effect.description = "Fixed lights take the color of a moving light's beam as it sweeps through them";
    effect.author      = "qlcconsole";
    effect.tab         = "Color";
    // Lights that cannot point, of those that make colours.
    effect.fixtureTypes = ["color", "fixed"];
    effect.catches      = true;
    effect.notes = "Put it on a layer with color pars, uplights or step bars. When the beam of a moving light crosses the light of one of them, it takes the beam's color, and it goes back to the layer's own color over the Trail when the beam moves on. A light with no color of its own from the layer comes up in the beam's color and goes back dark. It changes the color only; add Catch to the same layer to bring the lights up with it. Which lights count, and from where, is as for Catch.";

    effect.parameters = [
        { name: "catches", label: "Catches", description: "Whose color the lights take. Beams in This Layer: the moving lights of the same layer; with none in it, as Any Moving Beam. Any Moving Beam: every light in the show that can point, while it moves (one parked for 3 seconds does not count)",
          defaultValue: 0, values: ["Beams in This Layer", "Any Moving Beam"] },
        { name: "trail", label: "Trail", description: "How long a light takes to go back to the layer's color once the beam has moved on, in seconds", unit: "s",
          min: 0, max: 10, defaultValue: 1 },
        { name: "reach", label: "Reach", description: "How near is near enough: 100% is each light's own pool, more reaches further out", unit: "%",
          min: 25, max: 400, defaultValue: 100, tune: true },
        { name: "fadeUp", label: "Fade Up", description: "How long a light takes to react as the beam arrives, in seconds", unit: "s",
          min: 0, max: 5, defaultValue: 0.15, tune: true },
        { name: "strength", label: "Strength", description: "How far the light goes to the beam's color: 100% is all the way", unit: "%",
          min: 5, max: 100, defaultValue: 100, tune: true }
    ];

    function num(v, d) { return (v === undefined || v === null || isNaN(v)) ? d : Number(v); }

    effect.tick = function(fixtures, inputs, palettes, params, state) {
        var n = fixtures.length;
        var caught = inputs._caught !== undefined ? new Float32Array(inputs._caught) : null;
        var up = num(params.fadeUp, 0.15), down = num(params.trail, 1);
        var dt = num(inputs._dt, 0.02);
        var rise = up > 0 ? dt / up : 1, fall = down > 0 ? dt / down : 1;
        var strength = num(params.strength, 100) / 100;

        // The layer's color: what each light goes back to.
        var look = palettes.look || {};
        var base = look.colors && look.colors[0] && look.colors[0].r !== undefined
                 ? look.colors[0] : { r: 0, g: 0, b: 0 };
        // Colors under the effect in the list are its own: the layer does
        // not show them, so the effect does, all the time.
        var own = num(look.ownColors, 0) > 0;
        var ownDimmer = look.ownDimmer;

        // A head: how far it has gone, and the last color it was in.
        var at = state.at, first = at === undefined || at.length !== n * 4;
        if (first)
            at = state.at = new Float32Array(n * 4);

        var packed = typeof __packedAnswers !== "undefined" && __packedAnswers === true;
        var out, v;
        if (packed) {
            out = state.answers;
            if (out === undefined || out.values.length !== n * 4)
                out = state.answers = { keys: ["r", "g", "b", "dimmer"], values: new Float64Array(n * 4) };
            v = out.values;
            v.fill(NaN);
        } else {
            out = new Array(n);
        }
        for (var i = 0; i < n; i++) {
            var j = i * 4;
            var want = caught !== null && j < caught.length ? caught[j] : 0;
            var now = first ? want : at[j];
            now = now < want ? Math.min(want, now + rise) : Math.max(want, now - fall);
            if (want > 0) {
                // Another beam's color: across to it, not a jump.
                var k = at[j] > 0.01 ? Math.min(1, rise) : 1;
                for (var c = 1; c < 4; c++)
                    at[j + c] += (caught[j + c] - at[j + c]) * k;
            }
            at[j] = now;
            if (!packed) out[i] = {};
            if (now <= 0.0005 && !own)
                continue;           // the layer's own color, as the layer shows it
            var w = now * strength;
            var r = Math.round(base.r + (at[j + 1] * 255 - base.r) * w);
            var g = Math.round(base.g + (at[j + 2] * 255 - base.g) * w);
            var b = Math.round(base.b + (at[j + 3] * 255 - base.b) * w);
            if (packed) {
                v[j] = r; v[j + 1] = g; v[j + 2] = b;
                if (ownDimmer !== undefined) v[j + 3] = ownDimmer;
            } else {
                out[i] = { r: r, g: g, b: b };
                if (ownDimmer !== undefined) out[i].dimmer = ownDimmer;
            }
        }
        return out;
    };

    return effect;
})()
