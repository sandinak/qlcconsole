/*
  QLC+ Effect Script: Echo
  Every change of level and colour comes again behind itself, dimmer each
  time.

  The host keeps the tape and works the echoes out (effect.tape, OutputTape):
  a light shows the brighter of what it has now and its echoes.
*/
(function() {
    var effect = new Object;
    effect.apiVersion  = 3;
    effect.name        = "Echo";
    effect.description = "Repeats every flash and color behind itself, dimmer each time";
    effect.author      = "qlcconsole";
    effect.tab         = "Time";
    // The show's last seconds, kept by the host (OutputTape): lights only.
    effect.fixtureTypes = ["tape"];
    effect.tape        = true;
    effect.notes = "A flash comes again and again, each one dimmer; a light that goes out steps down instead. Color comes with it. Where the lights point, their gobos and their shutters stay with the show. A light is never dimmer with it than without, and never brighter than it just was. A look that stands still has no echo: put it under something that flashes, chases or snaps. More than 3 flashes a second can set off a seizure in someone with photosensitive epilepsy: post a warning, or stay at 3 or under. Lasers, flames, fog, curtains and other machines are never on the tape, and a light set to Show only is not either. STOP ALL and going into Operate clear it. The Grand Master, Blackout and Park are over it as over any look.";

    effect.parameters = [
        { name: "rate", label: "Speed", description: "Echoes a second (per beat on a speed master)",
          min: 0.5, max: 10, defaultValue: 2,
          warnAbove: 3, warning: "Over 3 a second: post a strobe warning" },
        { name: "keeps", label: "Each One Keeps", description: "How bright each echo is, of the one before it", unit: "%",
          min: 10, max: 90, defaultValue: 60 }
    ];

    function num(v, d) { return (v === undefined || v === null || isNaN(v)) ? d : Number(v); }

    effect.tick = function(fixtures, inputs, palettes, params) {
        var perSecond = num(inputs._timeRate, 1);
        var hz = Math.max(0.05, num(params.rate, 2)) * perSecond;
        var echo = hz > 0 ? { echo: num(params.keeps, 60) / 100, echoEvery: 1 / hz } : {};
        return fixtures.map(function() { return echo; });
    };

    return effect;
})()
