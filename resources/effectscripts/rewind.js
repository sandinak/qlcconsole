/*
  QLC+ Effect Script: Rewind
  The last seconds of the show's light, played backwards; then it lets go and
  the lights are back in the show.

  The host keeps the tape and writes the lights (effect.tape, OutputTape):
  each light is answered with how many seconds before the press it plays.
*/
(function() {
    var effect = new Object;
    effect.apiVersion  = 3;
    effect.name        = "Rewind";
    effect.description = "Plays the last seconds of light backwards, then goes back to the show";
    effect.author      = "qlcconsole";
    effect.tab         = "Time";
    // The show's last seconds, kept by the host (OutputTape): lights only.
    effect.fixtureTypes = ["tape"];
    effect.tape        = true;
    effect.lifecycle   = "oneshot";
    effect.onFinish    = "release";
    // One run is as long as what it plays: How Far Back, at that Speed.
    effect.runTime     = { of: "howFar", speed: "speed" };
    effect.naturalDurationMs = 2500;
    effect.notes = "Best on a hit: press it, and the lights run backwards through what they just did, movement, color and level together, and then they are back in the show. In a cue it plays back the end of the cue before, and lands in the new one. The show goes on underneath, so it comes back to where the show is by then. The last 8 seconds are kept, from when this effect is first in the show. Lasers, flames, fog, curtains and other machines are never on the tape, and a light set to Show only is not either. STOP ALL and going into Operate clear it. The Grand Master, Blackout and Park are over it as over any look.";

    effect.parameters = [
        { name: "howFar", label: "How Far Back", description: "How many seconds of light it plays backwards", unit: "s",
          min: 0.5, max: 8, defaultValue: 4 },
        { name: "speed", label: "Speed", description: "How fast it plays: 1x is as fast as it happened", unit: "x",
          min: 0.5, max: 4, defaultValue: 1.6 },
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
        return answers(fixtures, params, num(inputs.phase, 0) * num(params.howFar, 4));
    };

    return effect;
})()
