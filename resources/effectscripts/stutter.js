/*
  QLC+ Effect Script: Stutter
  The last moment of light, played over and over: a stuck record.

  The host keeps the tape and writes the lights (effect.tape, OutputTape):
  one repeat plays the last 1 / Speed seconds before the press.
*/
(function() {
    var effect = new Object;
    effect.apiVersion  = 3;
    effect.name        = "Stutter";
    effect.description = "Plays the last moment of light over and over, like a stuck record";
    effect.author      = "qlcconsole";
    effect.tab         = "Time";
    // The show's last seconds, kept by the host (OutputTape): lights only.
    effect.fixtureTypes = ["tape"];
    effect.tape        = true;
    effect.cycleParam  = "rate";
    effect.notes = "Each repeat is the last moment before the press: at 2 a second, the last half second. On a speed master it repeats on the beat. Best on a hit, just after something has moved or flashed: a look that stands still has nothing to repeat. Set Runs to a number for that many repeats. More than 3 flashes a second can set off a seizure in someone with photosensitive epilepsy: post a warning, or stay at 3 or under. Lasers, flames, fog, curtains and other machines are never on the tape, and a light set to Show only is not either. STOP ALL and going into Operate clear it. The Grand Master, Blackout and Park are over it as over any look.";

    effect.parameters = [
        { name: "rate", label: "Speed", description: "Repeats a second (per beat on a speed master)",
          min: 0.5, max: 10, defaultValue: 2,
          warnAbove: 3, warning: "Over 3 a second: post a strobe warning" },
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
        var rate = Math.max(0.05, num(params.rate, 2));
        // _time runs in beats on a speed master: what that is a second.
        var perSecond = num(inputs._timeRate, 1);
        var length = 1 / Math.max(0.125, rate * perSecond);
        var counted = num(inputs._runs, 0) > 0;
        if (counted && inputs._ended)
            return answers(fixtures, params, 0);
        var turn = counted && inputs._cycles !== undefined ? inputs._cycles : num(inputs._time, 0) * rate;
        var at = turn + 1e-6 - Math.floor(turn + 1e-6);
        return answers(fixtures, params, length * (1 - at));
    };

    return effect;
})()
