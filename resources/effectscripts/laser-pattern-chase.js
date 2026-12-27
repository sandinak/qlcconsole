/*
  QLC+ Effect Script: Laser Pattern Chase
  Steps lasers through their patterns on the beat, as Gobo Chase steps a
  gobo wheel. Emits the `pattern` intent: a 0-based index into the
  laser's selectable patterns (the host skips "off", "sound" and "auto"
  slots and goes round again past the last).

  Pattern only: the laser's on/off, colour and size stay with the scene,
  and a hazardous laser still needs its hold to light at all.

  Pure & testable: driven by the beat clock / inputs._time; random order
  from a hash, not Math.random.
*/
(function() {
    var effect = new Object;
    effect.apiVersion  = 1;
    effect.name        = "Laser Pattern Chase";
    effect.description = "Steps lasers through their patterns on the beat";
    effect.author      = "qlcconsole";
    effect.fixtureTypes = ["laser"];
    effect.palettes    = [];
    effect.notes = "A new pattern on every step -- on the beat (Division: how often) or free at Speed patterns a second -- through the laser's own patterns (its pattern channel, or a gobo wheel where the definition files its patterns as gobos; off, sound and auto slots are skipped). Order: in order, back and forth, or random. First and Patterns: which of them to use. Lights: all on the same pattern, or each a step on from the last. Only the pattern is set: turning the laser on, its colour and size stay with the scene, and a hazardous laser still needs its hold.";

    effect.parameters = [
        { name: "timing",   label: "Timing", description: "Change on the beat, or free at Speed", defaultValue: 0,
          values: ["On the beat", "Free (speed)"] },
        { name: "division", description: "On the beat: how often it changes", defaultValue: 2,
          values: ["Every bar", "Every 2 beats", "Every beat", "Twice a beat", "4 a beat"] },
        { name: "speed",    description: "Free: patterns a second (per beat on a speed master)", min: 0.05, max: 10, defaultValue: 1 },
        { name: "order",    description: "The order it goes through them", defaultValue: 0,
          values: ["In order", "Back and forth", "Random"] },
        { name: "first",    label: "First", description: "The first pattern to use (1 is the laser's first)", min: 1, max: 64, defaultValue: 1 },
        { name: "count",    label: "Patterns", description: "How many patterns to use", min: 2, max: 64, defaultValue: 8 },
        { name: "lights",   label: "Lights", description: "All on the same pattern, or each a step on", defaultValue: 0,
          values: ["Same pattern", "Each a step on"] }
    ];

    var DIVISION_STEPS = [0.25, 0.5, 1, 2, 4];
    function num(v, d) { return (v === undefined || v === null || isNaN(v)) ? d : Number(v); }
    function clamp(v, lo, hi) { return v < lo ? lo : (v > hi ? hi : v); }
    function hash(a, b) {
        var x = Math.sin(a * 12.9898 + b * 78.233 + 0.5) * 43758.5453;
        return x - Math.floor(x);
    }

    effect.tick = function(fixtures, inputs, palettes, params, state) {
        var onBeat = Math.round(num(params.timing, 0)) === 0;
        var perBeat = DIVISION_STEPS[clamp(Math.round(num(params.division, 2)), 0, 4)];
        var pos;
        if (onBeat && num(inputs._bpm, 0) > 0 && inputs._beatPos !== undefined)
            pos = num(inputs._beatPos, 0) * perBeat;
        else
            pos = num(inputs._time, 0) * num(params.speed, 1);
        var step = Math.floor(pos);
        var order = Math.round(num(params.order, 0));
        var first = Math.max(1, Math.round(num(params.first, 1))) - 1;
        var count = Math.max(2, Math.round(num(params.count, 8)));
        var offset = Math.round(num(params.lights, 0)) === 1;

        // The step's place among the patterns used, 0 .. count - 1.
        function place(k) {
            if (order === 1) {
                var span = 2 * (count - 1);
                var q = ((k % span) + span) % span;
                return q < count ? q : span - q;
            }
            if (order === 2)
                return Math.floor(hash(k, 61) * count);
            return ((k % count) + count) % count;
        }

        // A light's place: its own fixture, not its arm (one laser, one pattern).
        var ids = [], rank = {};
        for (var i = 0; i < fixtures.length; i++)
            if (rank[fixtures[i].id] === undefined) {
                rank[fixtures[i].id] = ids.length;
                ids.push(fixtures[i].id);
            }
        return fixtures.map(function(f) {
            var k = step + (offset ? rank[f.id] : 0);
            return { pattern: first + place(k) };
        });
    };

    return effect;
})()
