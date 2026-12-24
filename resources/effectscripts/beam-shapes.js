/*
  QLC+ Effect Script: Beam Shapes

  Shapes in the air from a line of beams: a curtain (all parallel), a fan,
  a tent (all meeting over the middle), a cross (each side to the other),
  scissors (neighbours crossing; on a two-arm light, its arms opening as a
  V) and a wave rolling along the curtain -- held, or snapping between two
  shapes on the beat.

  Position only
  ─────────────
  Each head gets a point in the air in WORLD space (metres) and returns
  {aimX, aimY, aimZ}; the host's AimSolver turns that into its pan and tilt,
  so every head -- every arm of a two-arm light -- points from wherever it
  is. Colour and dimmer stay with the scene's own looks. Needs the lights
  placed on the plot; unplaced, they all sit at the middle and the shapes
  still open by their order along the line.

  World axes, as Stage Shape: X across the stage, Y upstage, Z up.

  Pure & testable: driven by the beat clock / inputs._time.
*/
(function () {
    var effect = new Object;
    effect.apiVersion   = 1;
    effect.name         = "Beam Shapes";
    effect.description  = "Beams make shapes in the air: curtain, fan, tent, cross, scissors, wave";
    effect.author       = "qlcconsole";
    effect.fixtureTypes = ["moving"];
    effect.palettes     = [];
    effect.notes = "Position only: each head (each arm of a two-arm light) aims at its own point in the air, so a line of beams makes a shape. Shape: Curtain (all parallel), Fan (opening out from the middle), Tent (all meeting over the middle), Cross (each side crossing to the other), Scissors (neighbours crossing; a two-arm light's arms open as a V) or Wave (a ripple rolls along the curtain). Then: a second shape to snap to and back on every step -- on the beat (Division: how often) or free at Speed -- or hold the first. Move: how much of a step the beams take to get there. Height: how far above the lights the shape is (a minus height points it below them, for lights hung on a truss). Lean: how far toward the audience. Width: how far the fan, scissors and wave open. Colour and dimmer stay with the scene's looks; place the lights on the plot so each aims from where it is.";

    var SHAPES = ["Curtain", "Fan", "Tent", "Cross", "Scissors", "Wave"];

    effect.parameters = [
        { name: "shape",    description: "The shape", defaultValue: 1, values: SHAPES },
        { name: "then",     label: "Then", description: "A shape to snap to and back each step, or hold the first",
          defaultValue: 3, values: ["Hold the shape"].concat(SHAPES) },
        { name: "timing",   label: "Timing", description: "Change on the beat, or free at Speed", defaultValue: 0,
          values: ["On the beat", "Free (speed)"] },
        { name: "division", description: "On the beat: how often it changes", defaultValue: 1,
          values: ["Every bar", "Every 2 beats", "Every beat", "Twice a beat", "4 a beat"] },
        { name: "speed",    description: "Free: changes a second (per beat on a speed master)", min: 0.05, max: 8, defaultValue: 0.5 },
        { name: "move",     label: "Move", description: "How much of a step the beams take to get there", min: 0, max: 1, defaultValue: 0.4 },
        { name: "height",   label: "Height", description: "How far above the lights (minus: below)", unit: "cm",
          min: -3000, max: 3000, defaultValue: 600 },
        { name: "lean",     label: "Lean", description: "How far toward the audience", unit: "cm",
          min: -3000, max: 3000, defaultValue: 200 },
        { name: "width",    label: "Width", description: "How far the fan, scissors and wave open", unit: "cm",
          min: 0, max: 3000, defaultValue: 600 }
    ];

    var DIVISION_STEPS = [0.25, 0.5, 1, 2, 4];

    function num(v, d) { return (v === undefined || v === null || isNaN(v)) ? d : Number(v); }
    function clamp(v, lo, hi) { return v < lo ? lo : (v > hi ? hi : v); }
    function ease(t) { return 0.5 - 0.5 * Math.cos(Math.PI * clamp(t, 0, 1)); }

    effect.tick = function (fixtures, inputs, palettes, params, state) {
        var n = fixtures.length;
        if (n === 0) return [];

        var shapeA = clamp(Math.round(num(params.shape, 1)), 0, SHAPES.length - 1);
        var thenIdx = clamp(Math.round(num(params.then, 3)), 0, SHAPES.length);
        var shapeB = thenIdx === 0 ? shapeA : thenIdx - 1;
        var onBeat = Math.round(num(params.timing, 0)) === 0;
        var speed = Math.max(0.001, num(params.speed, 0.5));
        var perBeat = DIVISION_STEPS[clamp(Math.round(num(params.division, 1)), 0, 4)];
        var move = clamp(num(params.move, 0.4), 0, 1);
        var height = num(params.height, 600) / 100.0;
        var lean = num(params.lean, 200) / 100.0;
        var width = Math.max(0, num(params.width, 600)) / 100.0;
        var t = num(inputs._time, 0);

        // The step clock: on the beat when there is one, else free.
        var pos;
        if (onBeat && num(inputs._bpm, 0) > 0 && inputs._beatPos !== undefined)
            pos = num(inputs._beatPos, 0) * perBeat;
        else
            pos = t * speed;
        var step = Math.floor(pos), fr = pos - step;
        var now = (step & 1) ? shapeB : shapeA;
        var was = (step & 1) ? shapeA : shapeB;
        if (step === 0 && pos >= 0 && fr < move) was = now;     // nothing to come from yet
        var k = move > 0 ? ease(fr / move) : 1;

        // The line: the heads that point, in order across the stage (then
        // arm by arm), and the middle of where they are.
        var heads = [], i;
        var cx = 0, cy = 0, cz = 0;
        for (i = 0; i < n; i++) {
            var f = fixtures[i];
            if (!f.hasPanTilt) continue;
            var p = f.pos || { x: 0, y: 0, z: 0 };
            heads.push({ i: i, id: f.id, head: num(f.head, 0), x: num(p.x, 0), y: num(p.y, 0), z: num(p.z, 0) });
            cx += num(p.x, 0); cy += num(p.y, 0); cz += num(p.z, 0);
        }
        var m = heads.length;
        var out = new Array(n);
        for (i = 0; i < n; i++) out[i] = {};
        if (m === 0) return out;
        cx /= m; cy /= m; cz /= m;
        heads.sort(function (a, b) {
            if (a.x !== b.x) return a.x - b.x;
            if (a.id !== b.id) return a.id - b.id;
            return a.head - b.head;
        });
        // How many pointing heads each light has, and each head's place on its
        // light: a two-arm light's arms open as a V in Scissors.
        var armsOf = {}, armNo = {};
        for (i = 0; i < m; i++) {
            var h = heads[i];
            armNo[i] = armsOf[h.id] === undefined ? 0 : armsOf[h.id];
            armsOf[h.id] = armNo[i] + 1;
        }

        // Where head @p r (its rank along the line) aims in shape @p sh.
        function target(sh, r) {
            var h = heads[r];
            var s = m > 1 ? -1 + 2 * r / (m - 1) : 0;      // -1 .. 1 along the line
            var x = h.x, y = h.y - lean, z = h.z + height;
            switch (sh) {
                case 1:     // Fan: out from the middle
                    x = h.x + s * width;
                    break;
                case 2:     // Tent: all to one point over the middle
                    x = cx; y = cy - lean; z = cz + height;
                    break;
                case 3:     // Cross: each side over to the other
                    x = cx - (h.x - cx) - s * width * 0.5;
                    break;
                case 4: {   // Scissors: neighbours cross; a light's arms open as a V
                    var sign;
                    if (armsOf[h.id] > 1) sign = (armNo[r] % 2 === 0) ? -1 : 1;
                    else sign = (r % 2 === 0) ? -1 : 1;
                    x = h.x + sign * width * 0.5;
                    break;
                }
                case 5: {   // Wave: a ripple rolls along the curtain
                    var ph = t * speed - (m > 1 ? r / (m - 1) : 0);
                    y = h.y - lean - Math.sin(2 * Math.PI * ph) * width * 0.5;
                    break;
                }
                default:    // Curtain: all parallel
                    break;
            }
            return [x, y, z];
        }

        for (var r = 0; r < m; r++) {
            var a = target(was, r), b = target(now, r);
            out[heads[r].i] = {
                aimX: a[0] + (b[0] - a[0]) * k,
                aimY: a[1] + (b[1] - a[1]) * k,
                aimZ: a[2] + (b[2] - a[2]) * k
            };
        }
        return out;
    };

    return effect;
})()
