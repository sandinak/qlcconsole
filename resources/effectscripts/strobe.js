/*
  QLC+ Effect Script: Strobe
  One strobe for a mixed set of lights. A light with a strobe of its own
  (fixture.ownStrobe: a strobe channel, or a strobe range on its shutter)
  is told the speed (the `strobe` answer, flashes a second) and does the
  flashing itself; the rest are flashed by level, all on the same clock.

  Which lights it drives is the host's rule (the "strobe" fixture type,
  FixtureRest::takesStrobe()): lights only, never a curtain, a relay, a
  flame or a hazer, and a laser only when Lasers says so -- and then only
  by its own strobe, so the effect never turns a laser on.

  Pure & testable: driven by inputs._time.
*/
(function() {
    var effect = new Object;
    effect.apiVersion  = 1;
    effect.name        = "Strobe";
    effect.description = "Flashes any light: by its own strobe where it has one, by level where it has none";
    effect.author      = "qlcconsole";
    effect.tab         = "Intensity";
    effect.cycleParam  = "rate";
    effect.fixtureTypes = ["strobe"];
    effect.notes = "Speed is in flashes a second. A light with a strobe of its own uses it; the others are flashed by level, all together. A light's own strobe is only as exact as its definition: most say no more than slow to fast, taken here as 1 to 20 a second, and it keeps its own time. Set Runs to Once for a single flash, or to a number of flashes: those are flashed by level on every light. Pick Use: By level to have every light at the same speed and in step. Flash Length is for the lights flashed by level. More than 3 flashes a second can set off a seizure in someone with photosensitive epilepsy: post a warning, or stay at 3 or under. Lasers are left out unless Lasers says otherwise.";

    var FASTEST = 10;       // flashes a second, whatever the speed master does
    var SHORTEST = 0.045;   // seconds on, and off: longer than a frame at 25 a second

    effect.parameters = [
        { name: "rate", label: "Speed", description: "Flashes a second (per beat on a speed master)",
          min: 0.5, max: 10, defaultValue: 3,
          warnAbove: 3, warning: "Over 3 a second: post a strobe warning" },
        { name: "length", label: "Flash Length", description: "How much of each flash is lit, for the lights flashed by level",
          min: 5, max: 90, defaultValue: 30, unit: "%" },
        { name: "use", label: "Use", description: "Each light's own strobe where it has one, or every light flashed by level (same speed, in step)",
          defaultValue: 0, values: ["Own strobe", "By level"] },
        { name: "lasers", label: "Lasers", description: "Leave lasers out, or strobe the ones with a strobe of their own (it never turns one on)",
          defaultValue: 0, values: ["Left out", "Strobe too"], tune: true }
    ];

    function num(v, d) { return (v === undefined || v === null || isNaN(v)) ? d : Number(v); }

    effect.tick = function(fixtures, inputs, palettes, params, state) {
        var set = Math.max(0.05, num(params.rate, 3));
        var rate = set;
        // _time runs in beats on a speed master: what that is a second.
        var perSecond = num(inputs._timeRate, 1);
        while (rate * perSecond > FASTEST)
            rate /= 2;                      // half time: still on the beat
        var hz = rate * perSecond;

        // Once or N times: that many flashes exactly, so every light is
        // flashed by level (its own strobe can't count), and it ends dark.
        var counted = num(inputs._runs, 0) > 0;
        var lit = 1;
        if (counted && inputs._ended)
            lit = 0;
        else if (hz > 0) {
            var period = 1 / hz;
            var on = period * num(params.length, 30) / 100;
            on = Math.min(Math.max(on, SHORTEST), period - SHORTEST);
            // A counted one flashes at once, wherever the speed master is.
            var turn = counted && inputs._cycles !== undefined
                     ? inputs._cycles * rate / set : num(inputs._time, 0) * rate;
            // A hair early counts as on time: 0.3 * 10 is not quite 3.
            var at = (turn + 1e-6 - Math.floor(turn + 1e-6)) * period;
            lit = at < on ? 1 : 0;
        }
        var own = !counted && Math.round(num(params.use, 0)) === 0;
        var level = { dimmer: lit };
        var strobe = hz > 0 ? { strobe: hz, dimmer: 1 } : { dimmer: 1 };
        var laser = hz > 0 ? { strobe: hz } : {};
        return fixtures.map(function(f) {
            if (f.isLaser)
                return counted ? {} : laser;
            return own && f.ownStrobe ? strobe : level;
        });
    };

    return effect;
})()
