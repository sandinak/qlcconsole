/*
  QLC+ Effect Script: Catch
  Lights that cannot point answer the ones that can: a par comes up (or
  ducks) as a moving light's beam sweeps through its light, a step bar cell
  by cell as it crosses the steps, and goes back over a trail.

  Where every beam is, what it lands on and how much of each head's own
  light it is in is the host's work (effect.catches, LightCatch): it comes
  in as inputs._caught, four numbers a head -- how much (0..1), and the
  colour of it. This only turns that into a level, eased up and down.

  A share of what the layer gives each light: its colour and its Dimmer stay
  the layer's, and it is never brighter than that.
*/
(function() {
    var effect = new Object;
    effect.apiVersion  = 2;
    effect.name        = "Catch";
    effect.description = "Fixed lights come up, or duck, as a moving light's beam sweeps through them";
    effect.author      = "qlcconsole";
    effect.tab         = "Intensity";
    // Lights that cannot point. The ones that can are what they catch.
    effect.fixtureTypes = ["fixed"];
    effect.catches      = true;
    effect.notes = "Put it on a layer with pars, uplights or step bars. When the beam of a moving light crosses the light of one of them, it comes up (or ducks), and it goes back over the Trail when the beam moves on. A hung light counts from its own light: where it lands, and up to head height over that. A light on the floor or in a step counts from where it stands, a bar cell by cell. Only beams that are lit count, a beam at half brings a light half way, and one stopped by a closed curtain does not reach what is behind it. Beams in This Layer are the moving lights of the same layer; if it has none, it is Any Moving Beam: every light that can point, while it moves. One that has stood still for 3 seconds is a parked wash and does not count. A Person is whoever the layer's Aim follows, a follow spot's subject too. It is never brighter than the layer's own Dimmer. It goes by the plot: a light has to be placed on it, and pointed. Lasers, flames, hazers and curtains never take part.";

    effect.parameters = [
        { name: "catches", label: "Catches", description: "What the lights react to. Beams in This Layer: the moving lights of the same layer; with none in it, as Any Moving Beam. Any Moving Beam: every light in the show that can point, while it moves (one parked for 3 seconds does not count). A Person: whoever the layer's Aim follows",
          defaultValue: 0, values: ["Beams in This Layer", "Any Moving Beam", "A Person"] },
        { name: "arrive", label: "When It Arrives", description: "Come up to the layer's level, or duck away from it",
          defaultValue: 0, values: ["Come Up", "Duck"] },
        { name: "trail", label: "Trail", description: "How long a light takes to go back once the beam has moved on, in seconds", unit: "s",
          min: 0, max: 10, defaultValue: 1 },
        { name: "reach", label: "Reach", description: "How near is near enough: 100% is each light's own pool, more reaches further out", unit: "%",
          min: 25, max: 400, defaultValue: 100, tune: true },
        { name: "fadeUp", label: "Fade Up", description: "How long a light takes to react as the beam arrives, in seconds", unit: "s",
          min: 0, max: 5, defaultValue: 0.15, tune: true },
        { name: "away", label: "Level With No Beam", description: "The share of the layer's level a light keeps while nothing is on it", unit: "%",
          min: 0, max: 100, defaultValue: 0, tune: true, activeWhen: [{ param: "arrive", is: [0] }] },
        { name: "under", label: "Level When Ducked", description: "The share of the layer's level a light ducks to while the beam is on it", unit: "%",
          min: 0, max: 100, defaultValue: 10, tune: true, activeWhen: [{ param: "arrive", is: [1] }] }
    ];

    function num(v, d) { return (v === undefined || v === null || isNaN(v)) ? d : Number(v); }

    effect.tick = function(fixtures, inputs, palettes, params, state) {
        var n = fixtures.length;
        var caught = inputs._caught !== undefined ? new Float32Array(inputs._caught) : null;
        var up = num(params.fadeUp, 0.15), down = num(params.trail, 1);
        var dt = num(inputs._dt, 0.02);
        var rise = up > 0 ? dt / up : 1, fall = down > 0 ? dt / down : 1;
        var duck = Math.round(num(params.arrive, 0)) === 1;
        // What a light shows with nothing on it, and with all of it.
        var from = duck ? 1 : num(params.away, 0) / 100;
        var to = duck ? num(params.under, 10) / 100 : 1;

        var at = state.at, first = at === undefined || at.length !== n;
        if (first)
            at = state.at = new Float32Array(n);

        // Answers as numbers when the host reads them (thousands of cells).
        var packed = typeof __packedAnswers !== "undefined" && __packedAnswers === true;
        var out, v;
        if (packed) {
            out = state.answers;
            if (out === undefined || out.values.length !== n * 2)
                out = state.answers = { keys: ["level", "dimmer"], values: new Float64Array(n * 2) };
            v = out.values;
            v.fill(NaN);
        } else {
            out = new Array(n);
        }
        for (var i = 0; i < n; i++) {
            var want = caught !== null && i * 4 < caught.length ? caught[i * 4] : 0;
            var now = first ? want : at[i];
            now = now < want ? Math.min(want, now + rise) : Math.max(want, now - fall);
            at[i] = now;
            var level = from + (to - from) * now;
            // At the layer's own level: nothing written, it is the layer's.
            if (level >= 0.9995) {
                if (!packed) out[i] = {};
                continue;
            }
            // A bar's cell by its own level (its dimmer, if any, is the
            // whole bar's); a one-cell light, or a dimmer cell, by its dimmer.
            var f = fixtures[i];
            var cell = f.heads > 1 && (f.headRGB !== false || f.headWhite);
            if (packed)
                v[i * 2 + (cell ? 0 : 1)] = level;
            else
                out[i] = cell ? { level: level } : { dimmer: level };
        }
        return out;
    };

    return effect;
})()
