(function() {
    var effect = new Object;
    effect.apiVersion   = 1;
    effect.name         = "My Swell";
    effect.description  = "A slow wave along the lights";
    effect.fixtureTypes = ["dimmer"];

    effect.parameters = [
        { name: "speed", description: "Speed",
          min: 0.1, max: 1, defaultValue: 0.3 },
        { name: "depth", description: "Depth",
          min: 0, max: 1, defaultValue: 0.9 }
    ];

    effect.tick = function(fixtures, inputs, palettes, params) {
        var turn = inputs._time * params.speed;
        return fixtures.map(function(light, i) {
            var place = i / fixtures.length;
            var glow = 0.5 + 0.5 * Math.sin((turn - place) * 2 * Math.PI);   // this line
            return { dimmer: 1 - params.depth * (1 - glow) };
        });
    };

    return effect;
})()
