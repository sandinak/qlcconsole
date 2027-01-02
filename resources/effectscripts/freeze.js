/*
  QLC+ Effect Script: Freeze
  Every light held as it was when it was pressed, or some seconds before.

  The host keeps the tape and writes the lights (effect.tape, OutputTape).
*/
(function() {
    var effect = new Object;
    effect.apiVersion  = 3;
    effect.name        = "Freeze";
    effect.description = "Holds every light as it was at the press, while the show goes on underneath";
    effect.author      = "qlcconsole";
    effect.tab         = "Time";
    // The show's last seconds, kept by the host (OutputTape): lights only.
    effect.fixtureTypes = ["tape"];
    effect.tape        = true;
    effect.notes = "Movement, color, gobo and level all stop where they are. The show goes on underneath: let go, and the lights are where it is by then. Frozen At goes back from the press: put it on a fader or a knob and it is a scratch, backwards and forwards through the last 8 seconds. Lasers, flames, fog, curtains and other machines are never on the tape, and a light set to Show only is not either. STOP ALL and going into Operate clear it. The Grand Master, Blackout and Park are over it as over any look.";

    effect.parameters = [
        { name: "ago", label: "Frozen At", description: "How long before the press, in seconds: 0 is the press itself. On a fader or a knob it scrubs through the last seconds", unit: "s",
          min: 0, max: 8, defaultValue: 0 },
        { name: "movers", label: "Moving Lights", description: "Which moving lights are on the tape. Follow Spots Stay Live: a light a follow spot is pointing stays with its person",
          defaultValue: 0, values: ["Follow Spots Stay Live", "All on the Tape", "All Stay Live"] }
    ];

    function num(v, d) { return (v === undefined || v === null || isNaN(v)) ? d : Number(v); }

    // The lights left as they are: live.
    function live(f, movers) {
        return movers === 2 ? f.hasPanTilt : movers === 0 ? f.followSpot === true : false;
    }

    function answers(fixtures, params, back) {
        var movers = Math.round(num(params.movers, 0));
        var played = { tape: back }, none = {};
        return fixtures.map(function(f) { return live(f, movers) ? none : played; });
    }

    effect.tick = function(fixtures, inputs, palettes, params) {
        return answers(fixtures, params, num(params.ago, 0));
    };

    return effect;
})()
