/*
  QLC+ Effect Script: Voices
  Whoever is singing is lit: a light comes up as far as somebody whose mic is
  up stands in its light, and one that can point is sent to them, dark, and
  opens when it is there.

  Who sings (their live input, Connections > Live inputs), how far each head
  has them in its light and which moving light has whom is the host's work
  (effect.voices, VoiceLights): it comes in as inputs._voices, four numbers a
  head -- the share of the layer's level it has, and the point on the stage it
  aims at, not a number while it is left to the layer's own aim. This only
  says it back.

  A share of what the layer gives each light: its colour and its Dimmer stay
  the layer's, and it is never brighter than that. With no mic heard at all
  every share is 1: the layer as it is without the effect.
*/
(function() {
    var effect = new Object;
    effect.apiVersion  = 3;
    effect.name        = "Voices";
    effect.description = "Whoever is singing is lit: lights come up on, and go to, the people whose mics are up";
    effect.author      = "qlcconsole";
    effect.tab         = "Intensity";
    // Any light. What isn't one never gets here: it follows live inputs.
    effect.fixtureTypes = ["light"];
    effect.voices       = true;
    effect.notes = "It needs the mics' levels from the mixer (Connections, Show control & sync, Live inputs) and whose mic each one is: pick that there, or in Edit Target. Lights that cannot point come up as far as the singer stands in their light. Lights that can are sent to a singer dark, open when they get there, and stay until the singer has stopped, walking along when the singer's place moves. With an Aim in the layer at somebody who has a mic, it is only for them. If no mic is heard at all, because the mixer or the network is gone, the layer plays as it would without this effect: nobody is left in the dark. It is never brighter than the layer's own Dimmer. It goes by the plot: lights and people have to be placed on it. Lasers, flames, hazers, relays and curtains never take part.";

    effect.parameters = [
        { name: "above", label: "Sings Above", description: "How loud a mic is before it counts as singing, on the mixer's meter: 100% is the top, 0% is 60 dB under it", unit: "%",
          min: 5, max: 95, defaultValue: 45 },
        { name: "hold", label: "Hold", description: "How long a singer may pause and still be lit: a breath is not the end of the phrase, in seconds", unit: "s",
          min: 0, max: 10, defaultValue: 1 },
        { name: "idle", label: "Level When Not Singing", description: "The share of the layer's level a light keeps while nobody it is on sings", unit: "%",
          min: 0, max: 100, defaultValue: 10 },
        { name: "whole", label: "All Singing", description: "When the whole layer comes up instead of singer by singer. Most of Them: two thirds of the mics, and three at least",
          defaultValue: 0, values: ["Most of Them", "Everyone", "Never"] },
        { name: "each", label: "Lights for Each Singer", description: "How many of the layer's moving lights go to one singer. All of Them: shared out among whoever sings",
          defaultValue: 2, values: ["All of Them", "1", "2", "3", "4"] },
        { name: "fadeUp", label: "Fade Up", description: "How long a light takes to come up as somebody starts, in seconds", unit: "s",
          min: 0, max: 5, defaultValue: 0.15, tune: true },
        { name: "fadeDown", label: "Fade Down", description: "How long it takes to go out once they have stopped, in seconds", unit: "s",
          min: 0, max: 10, defaultValue: 0.8, tune: true },
        { name: "swell", label: "Swells With the Voice", description: "How much of the light follows how loud they sing. 0%: singing or not", unit: "%",
          min: 0, max: 100, defaultValue: 30, tune: true },
        { name: "spill", label: "Ignore Spill Below", description: "A mic this far under the loudest one only hears that singer, and does not count", unit: "dB",
          min: 3, max: 60, defaultValue: 15, tune: true },
        { name: "reach", label: "Reach", description: "How near a light that cannot point has to be: 100% is each light's own pool, more reaches further out", unit: "%",
          min: 25, max: 400, defaultValue: 100, tune: true }
    ];

    effect.tick = function(fixtures, inputs, palettes, params, state) {
        var n = fixtures.length;
        var voices = inputs._voices !== undefined ? new Float32Array(inputs._voices) : null;

        // Answers as numbers when the host reads them (thousands of cells).
        var packed = typeof __packedAnswers !== "undefined" && __packedAnswers === true;
        var out, v;
        if (packed) {
            out = state.answers;
            if (out === undefined || out.values.length !== n * 5)
                out = state.answers = { keys: ["level", "dimmer", "aimX", "aimY", "aimZ"], values: new Float64Array(n * 5) };
            v = out.values;
            v.fill(NaN);
        } else {
            out = new Array(n);
        }
        for (var i = 0; i < n; i++) {
            var has = voices !== null && i * 4 + 3 < voices.length;
            var level = has ? voices[i * 4] : 1;
            var aims = has && !isNaN(voices[i * 4 + 1]);
            var a = packed ? null : (out[i] = {});
            if (aims) {
                for (var k = 0; k < 3; k++) {
                    if (packed)
                        v[i * 5 + 2 + k] = voices[i * 4 + 1 + k];
                    else
                        a[k === 0 ? "aimX" : k === 1 ? "aimY" : "aimZ"] = voices[i * 4 + 1 + k];
                }
            }
            // At the layer's own level: nothing written, it is the layer's.
            if (level >= 0.9995)
                continue;
            // A bar's cell by its own level (its dimmer, if any, is the
            // whole bar's); a one-cell light, or a dimmer cell, by its dimmer.
            var f = fixtures[i];
            var cell = f.heads > 1 && (f.headRGB !== false || f.headWhite);
            if (packed)
                v[i * 5 + (cell ? 0 : 1)] = level;
            else
                a[cell ? "level" : "dimmer"] = level;
        }
        return out;
    };

    return effect;
})()
