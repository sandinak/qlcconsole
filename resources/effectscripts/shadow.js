/*
  QLC+ Effect Script: Shadow
  One light throws a person's shadow on the cyc, as tall as you say; or a
  red, a green and a blue one, whose shadows come out in colour.

  Which lights throw it, where the person has to stand for it, and how tall
  it comes out are the host's work (effect.shadow, ShadowCast): it comes in
  as inputs._shadow, one number a head -- 0 dark, 7 all of the layer's colour,
  else its red (1), green (2) and blue (4) parts, added.

  A share of what the layer gives each light: never brighter than its Dimmer.
*/
(function() {
    var effect = new Object;
    effect.apiVersion  = 1;
    effect.name        = "Shadow";
    effect.description = "Throws a person's shadow on the cyc as tall as you say, and gives the mark to stand on";
    effect.author      = "qlcconsole";
    effect.tab         = "Intensity";
    // Lights that cannot point.
    effect.fixtureTypes = ["fixed"];
    effect.shadow       = true;
    effect.notes = "Put it on a layer with a few pars on the floor, in front of a cyc, a drape or a wall. Say how tall the shadow should be: the layer picks the light that throws it and gives the mark for the person to stand on, and the rest of the layer's lights go dark. Nearer to the light is a taller shadow. The person is whoever the layer's Aim follows. In Colour takes three lights side by side that mix colours: one gives the red of the layer's colour, one the green, one the blue. Together they make the layer's colour, and where the person blocks one of them the other two show, so white light throws shadows in cyan, magenta and yellow. Once the cue plays the lights stay the ones it picked, so a person who walks makes the shadow grow or shrink. It is never brighter than the layer's own Dimmer. It goes by the plot: the lights, the cyc and the person have to be placed on it. Turn off anything else that washes the cyc, or the shadow is lost. Bars and strips, moving lights, lasers, flames, hazers and curtains never throw it.";

    effect.parameters = [
        { name: "what", label: "What", description: "One Giant: one light throws one shadow. In Colour: three lights side by side share the layer's colour, red, green and blue, and each throws a shadow in the colour of the other two",
          defaultValue: 0, values: ["One Giant", "In Colour"] },
        { name: "height", label: "Shadow Height", description: "How tall the shadow is on the cyc, from the stage deck to the top of the head", unit: "cm",
          min: 50, max: 1500, defaultValue: 487.68 },
        { name: "rest", label: "Other Lights", description: "The share of the layer's level the lights that don't throw the shadow keep", unit: "%",
          min: 0, max: 100, defaultValue: 0, tune: true }
    ];

    function num(v, d) { return (v === undefined || v === null || isNaN(v)) ? d : Number(v); }

    effect.tick = function(fixtures, inputs, palettes, params, state) {
        var n = fixtures.length;
        var parts = inputs._shadow !== undefined ? new Float32Array(inputs._shadow) : null;
        var rest = num(params.rest, 0) / 100;

        // The layer's colour, shared out by In Colour; white when it has none.
        var look = palettes.look || {};
        var c = look.colors && look.colors[0] && look.colors[0].r !== undefined
              ? look.colors[0] : { r: 255, g: 255, b: 255 };

        var out = new Array(n);
        for (var i = 0; i < n; i++) {
            var part = parts !== null && i < parts.length ? Math.round(parts[i]) : 7;
            var r = (part & 1) ? c.r : 0, g = (part & 2) ? c.g : 0, b = (part & 4) ? c.b : 0;
            if (part === 7) {
                out[i] = {};            // the layer's own colour and level
            } else if (part === 0 || (r === 0 && g === 0 && b === 0)) {
                // Not one of them, or its part is not in the layer's colour.
                var level = part === 0 ? rest : 0;
                var f = fixtures[i];
                var cell = f.heads > 1 && (f.headRGB !== false || f.headWhite);
                out[i] = level >= 0.9995 ? {} : cell ? { level: level } : { dimmer: level };
            } else {
                out[i] = { r: r, g: g, b: b };
            }
        }
        return out;
    };

    return effect;
})()
