---
slug: effects
title: Effects
menu_order: 9
parent: features
match_parent: yes
toc: yes
---
Put an effect on a group of lights and it runs wherever you aimed them,
most in the look's own colours. qlcconsole comes with more than 70, and 160 more
from WLED that your other lights can play along with a WLED. Here are a few.

Press **Try it** on any of them to play with it here. That's the app's own effect
running on a drawing in your browser. The follow spot
is the exception: that one is only a drawing, with a stick to push.

Every clip was recorded in the app. The stage clips are its
[Rig Overview](/features/rig-overview/), and the pixel clips are its effect
preview on a bigger grid.

<style>
.fx-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,300px),1fr));gap:1.3em;margin:1.2em 0 2em}
@media(min-width:1100px){.fx-grid{width:1040px;margin-left:calc(50% - 520px)!important;max-width:none!important}}
.fx-grid figure{margin:0;border-radius:10px;overflow:hidden;background:#16181c;color:#f1efe9;display:flex;flex-direction:column}
.fx-grid video{display:block;width:100%;height:auto;aspect-ratio:8/5;background:#000}
.fx-grid figcaption{padding:.8em 1em 1em;font-size:.95em;line-height:1.5;margin:0;text-align:left;color:#f1efe9}
.fx-grid{grid-auto-flow:dense}.fx-grid figure{position:relative;scroll-margin:5em 0 1em}
.fx-pic{display:block;width:100%;height:auto;aspect-ratio:8/5;object-fit:cover}
.fx-try{position:absolute;right:10px;top:10px;min-height:44px;padding:0 1em;border:0;border-radius:8px;background:#ff9f2e;color:#16181c;font:inherit;font-weight:700;cursor:pointer}
.fx-try:focus-visible{outline:3px solid #fff;outline-offset:-5px}
.fx-grid .fx-open{grid-column:1/-1;display:block;scroll-margin-top:5em}
.fx-open video,.fx-open .fx-pic{display:none}.fx-open iframe{display:block;width:100%;height:500px;border:0}
.fx-open .fx-try{top:auto;bottom:14px;right:14px;background:#3a3d45;color:#f1efe9}.fx-open figcaption{padding-right:9em;min-height:72px}
.fx-grid h3{font-size:1.15em;margin:0 0 .25em;color:#f1efe9}
.fx-grid p{margin:0 0 .5em}
.fx-grid .fx-for{margin:0;color:#b4b7bd;font-size:.93em}
.fx-grid .fx-more{margin:.6em 0 0}
.fx-grid .fx-more a{color:#ff9f2e}
@media(min-width:1100px){.fx-wide figure{flex-direction:row;align-items:center}.fx-wide video{width:64%;flex:none}.fx-wide figcaption{padding:1.2em 1.6em}}
.fx-play{margin:1.2em 0 2em;border-radius:10px;overflow:hidden;background:#16181c}
@media(min-width:1100px){.fx-play{width:1040px;margin-left:calc(50% - 520px)!important;max-width:none!important}}
.fx-play button{display:block;position:relative;width:100%;padding:0;border:0;background:#16181c;cursor:pointer}
.fx-play img{display:block;width:100%;height:auto;min-height:220px;object-fit:cover}
.fx-play span{position:absolute;left:50%;top:50%;transform:translate(-50%,-50%);padding:.7em 1.3em;border-radius:8px;background:#ff9f2e;color:#16181c;font-size:1.1rem;font-weight:700;white-space:nowrap}
.fx-play button:focus-visible{outline:3px solid #ff9f2e;outline-offset:-3px}
.fx-play iframe{display:block;width:100%;height:600px;border:0}
</style>

## It starts somewhere

These begin at the look's target, a performer or a prop, and travel out across the look's lights, by where they stand on the plot. With no target they begin at centre stage.

<div class="fx-grid">
<figure id="fire-spread"><video class="fx" width="640" height="400" muted loop playsinline preload="none" poster="../assets/fx-fire-spread-1.jpg" aria-label="Fire Spread playing"><source src="../assets/fx-fire-spread-1.mp4" type="video/mp4"></video><button type="button" class="fx-try" data-play="../assets/play-fx-1.html" data-fx="fire-spread" aria-label="Try Fire Spread">&#9654; Try it</button><figcaption><h3>Fire Spread</h3><p>The stage catches fire from one point and the fire runs outward, each light flaring as it catches.</p><p class="fx-for">Good for: a burning house, a dragon's breath, a last chorus</p></figcaption></figure>
<figure id="spell-spread"><video class="fx" width="640" height="400" muted loop playsinline preload="none" poster="../assets/fx-spell-spread-1.jpg" aria-label="Spell Spread playing"><source src="../assets/fx-spell-spread-1.mp4" type="video/mp4"></video><button type="button" class="fx-try" data-play="../assets/play-fx-1.html" data-fx="spell-spread" aria-label="Try Spell Spread">&#9654; Try it</button><figcaption><h3>Spell Spread</h3><p>One colour reaches each light in turn and stays. Until it arrives, a light keeps the look it had.</p><p class="fx-for">Good for: magic, a blush of sunrise, a change of mood</p></figcaption></figure>
</div>

## Colour and shimmer

On pars, pixel bars and strips alike.

<div class="fx-grid">
<figure id="rainbow"><video class="fx" width="640" height="400" muted loop playsinline preload="none" poster="../assets/fx-rainbow-1.jpg" aria-label="Rainbow playing"><source src="../assets/fx-rainbow-1.mp4" type="video/mp4"></video><button type="button" class="fx-try" data-play="../assets/play-fx-1.html" data-fx="rainbow" aria-label="Try Rainbow">&#9654; Try it</button><figcaption><h3>Rainbow</h3><p>Colour turns through every hue across the rig. Give it one colour and it makes a wave of that colour instead.</p><p class="fx-for">Good for: finales, curtain call</p></figcaption></figure>
<figure id="color-chase"><video class="fx" width="640" height="400" muted loop playsinline preload="none" poster="../assets/fx-color-chase-1.jpg" aria-label="Color Chase playing"><source src="../assets/fx-color-chase-1.mp4" type="video/mp4"></video><button type="button" class="fx-try" data-play="../assets/play-fx-1.html" data-fx="color-chase" aria-label="Try Color Chase">&#9654; Try it</button><figcaption><h3>Color Chase</h3><p>A band of one colour runs through the lights with a second colour behind it.</p><p class="fx-for">Good for: dance numbers, a driving verse</p></figcaption></figure>
<figure id="firelight"><video class="fx" width="640" height="400" muted loop playsinline preload="none" poster="../assets/fx-firelight-1.jpg" aria-label="Firelight playing"><source src="../assets/fx-firelight-1.mp4" type="video/mp4"></video><button type="button" class="fx-try" data-play="../assets/play-fx-1.html" data-fx="firelight" aria-label="Try Firelight">&#9654; Try it</button><figcaption><h3>Firelight</h3><p>Warm colours flicker, every light and every pixel on its own.</p><p class="fx-for">Good for: campfires, hearths, torches</p></figcaption></figure>
</div>

## Moving heads

Movement runs round wherever you aimed the lights, so the same effect works on any target.

<div class="fx-grid">
<figure id="ballyhoo"><video class="fx" width="640" height="400" muted loop playsinline preload="none" poster="../assets/fx-ballyhoo-1.jpg" aria-label="Ballyhoo playing"><source src="../assets/fx-ballyhoo-1.mp4" type="video/mp4"></video><button type="button" class="fx-try" data-play="../assets/play-fx-1.html" data-fx="ballyhoo" aria-label="Try Ballyhoo">&#9654; Try it</button><figcaption><h3>Ballyhoo</h3><p>Wide sweeps, each head on its own path.</p><p class="fx-for">Good for: walk-ins, award shows, a key change</p></figcaption></figure>
<figure id="stage-shape"><video class="fx" width="640" height="400" muted loop playsinline preload="none" poster="../assets/fx-stage-shape-1.jpg" aria-label="Stage Shape playing"><source src="../assets/fx-stage-shape-1.mp4" type="video/mp4"></video><button type="button" class="fx-try" data-play="../assets/play-fx-1.html" data-fx="stage-shape" aria-label="Try Stage Shape">&#9654; Try it</button><figcaption><h3>Stage Shape</h3><p>The heads share out a circle, line, star or polygon and draw it on the floor round your target.</p><p class="fx-for">Good for: framing a soloist</p></figcaption></figure>
<figure id="sweep"><video class="fx" width="640" height="400" muted loop playsinline preload="none" poster="../assets/fx-sweep-1.jpg" aria-label="Sweep playing"><source src="../assets/fx-sweep-1.mp4" type="video/mp4"></video><button type="button" class="fx-try" data-play="../assets/play-fx-1.html" data-fx="sweep" aria-label="Try Sweep">&#9654; Try it</button><figcaption><h3>Sweep</h3><p>The heads scan together, each a moment after the one before.</p><p class="fx-for">Good for: build-ups, big choruses</p></figcaption></figure>
</div>

## Follow spot

You fly this one yourself, from a game controller (on macOS and Linux for now).

<div class="fx-grid fx-wide">
<figure id="followspot"><video class="fx" width="960" height="600" muted loop playsinline preload="none" poster="../assets/fx-followspot-1.jpg" aria-label="Two heads following a performer across the stage"><source src="../assets/fx-followspot-1.mp4" type="video/mp4"></video><button type="button" class="fx-try" data-play="../assets/play-fx-1.html" data-fx="followspot" aria-label="Try Followspot">&#9654; Try it</button><figcaption><h3>Followspot</h3><p>Aim a few heads at a performer, push the stick, and they all walk across the stage together. Let go and they hold.</p><p class="fx-for">Good for: solos, and anyone who never stands in the same place twice</p><p class="fx-more"><a href="/features/running-the-show/#the-follow-spot">More on the follow spot</a></p></figcaption></figure>
</div>

## Pixel boxes, bars and strips

The Matrix effects treat a group of pixels as one picture, however many lights it's made of.

<div class="fx-grid">
<figure id="matrix-ripple"><video class="fx" width="640" height="400" muted loop playsinline preload="none" poster="../assets/fx-matrix-ripple-1.jpg" aria-label="Matrix Ripple playing"><source src="../assets/fx-matrix-ripple-1.mp4" type="video/mp4"></video><button type="button" class="fx-try" data-play="../assets/play-fx-1.html" data-fx="matrix-ripple" aria-label="Try Matrix Ripple">&#9654; Try it</button><figcaption><h3>Matrix Ripple</h3><p>Rings spread from the middle, on the beat or free.</p><p class="fx-for">Good for: a kick drum, water</p></figcaption></figure>
<figure id="matrix-spiral"><video class="fx" width="640" height="400" muted loop playsinline preload="none" poster="../assets/fx-matrix-spiral-1.jpg" aria-label="Matrix Spiral playing"><source src="../assets/fx-matrix-spiral-1.mp4" type="video/mp4"></video><button type="button" class="fx-try" data-play="../assets/play-fx-1.html" data-fx="matrix-spiral" aria-label="Try Matrix Spiral">&#9654; Try it</button><figcaption><h3>Matrix Spiral</h3><p>Arms of your colours turn round the middle.</p><p class="fx-for">Good for: dream sequences, hypnosis, a fairground</p></figcaption></figure>
<figure id="matrix-kaleidoscope"><video class="fx" width="640" height="400" muted loop playsinline preload="none" poster="../assets/fx-matrix-kaleidoscope-1.jpg" aria-label="Matrix Kaleidoscope playing"><source src="../assets/fx-matrix-kaleidoscope-1.mp4" type="video/mp4"></video><button type="button" class="fx-try" data-play="../assets/play-fx-1.html" data-fx="matrix-kaleidoscope" aria-label="Try Matrix Kaleidoscope">&#9654; Try it</button><figcaption><h3>Matrix Kaleidoscope</h3><p>Your colours tumble and mirror round the middle.</p><p class="fx-for">Good for: dream ballets, psychedelic numbers</p></figcaption></figure>
<figure id="matrix-noise"><video class="fx" width="640" height="400" muted loop playsinline preload="none" poster="../assets/fx-matrix-noise-1.jpg" aria-label="Matrix Noise playing"><source src="../assets/fx-matrix-noise-1.mp4" type="video/mp4"></video><button type="button" class="fx-try" data-play="../assets/play-fx-1.html" data-fx="matrix-noise" aria-label="Try Matrix Noise">&#9654; Try it</button><figcaption><h3>Matrix Noise</h3><p>Slow clouds of your colours drift across the pixels.</p><p class="fx-for">Good for: underscoring, dream scenes</p></figcaption></figure>
<figure id="matrix-rain"><video class="fx" width="640" height="400" muted loop playsinline preload="none" poster="../assets/fx-matrix-rain-1.jpg" aria-label="Matrix Rain playing"><source src="../assets/fx-matrix-rain-1.mp4" type="video/mp4"></video><button type="button" class="fx-try" data-play="../assets/play-fx-1.html" data-fx="matrix-rain" aria-label="Try Matrix Rain">&#9654; Try it</button><figcaption><h3>Matrix Rain</h3><p>Drops fall down the pixels with a fading tail.</p><p class="fx-for">Good for: storms, a computer screen</p></figcaption></figure>
<figure id="matrix-eq"><video class="fx" width="640" height="400" muted loop playsinline preload="none" poster="../assets/fx-matrix-eq-1.jpg" aria-label="Matrix EQ playing"><source src="../assets/fx-matrix-eq-1.mp4" type="video/mp4"></video><button type="button" class="fx-try" data-play="../assets/play-fx-1.html" data-fx="matrix-eq" aria-label="Try Matrix EQ">&#9654; Try it</button><figcaption><h3>Matrix EQ</h3><p>Equaliser bars follow the audio input. With no audio they move on the beat.</p><p class="fx-for">Good for: bands, dance floors</p></figcaption></figure>
</div>

## Make it yours

| You want to | So |
|---|---|
| **Find one** | Search by name or by what you mean: *breathe*, *circle*, *sky*. Each has a live preview, and the one you pick plays on the rig as you build. |
| **Change its colour** | Change the look's colour and most effects follow. Firelight keeps its own. |
| **Set how it crosses the rig** | **Spread** runs it left to right, out from the centre or round a target. |
| **Keep time with the music** | Tap the tempo, or follow MIDI clock. Up to 16 [speed masters](../../../docs/features/effects.md#speed-masters) each keep their own tempo, or follow another at anything from a quarter to four times its speed. |
| **Layer them** | A movement and a sparkle play together on the same lights. |
| **Ride it live** | Put its speed or its size on a fader in the Virtual Console. |
| **Show a picture** | Matrix Image plays a picture or a GIF across your pixels. |
| **Write your own** | Each effect is a short script. The [script reference](/guide/effects/script-api/) has the details. |

Every effect and setting is in the user guide:
[Effects](../../../docs/features/effects.md).

## Coming in 0.7

These are in the next release and aren't in the download yet.

| Effect | What it does |
|---|---|
| **Catch** | Fixed lights come up as a moving beam crosses them, or round a person as they walk. |
| **Ring** | Rings of light go out from a target, each from where it is at that moment. **Stomp** and **Heartbeat** are made from it. |
| **Mirror Ball** | Spots of light sweep across the set, as they would from a real mirror ball turning. |

Catch is easier to play with than to read about. This is a drawing in your browser, not the app. The settings have the names they have in the app.

<figure class="fx-play" id="play-catch"><button type="button" data-play="../assets/play-catch-1.html"><img src="../assets/play-catch-1.jpg" width="1040" height="560" loading="lazy" alt="A drawn stage: four pink beams cross two rows of pars, and the pars they have crossed are lit"><span>&#9654; Play with Catch</span></button></figure>

<div class="fx-grid">
<figure id="ring"><img class="fx-pic" src="../assets/play-ring-1.jpg" width="640" height="400" loading="lazy" alt="A drawn stage: a pink ring of light runs out across pars and steps from a performer"><button type="button" class="fx-try" data-play="../assets/play-fx-1.html" data-fx="ring" aria-label="Try Ring, Stomp and Heartbeat">&#9654; Try it</button><figcaption><h3>Ring, Stomp and Heartbeat</h3><p>Drag the performer and watch where each ring starts.</p></figcaption></figure>
<figure id="mirror-ball"><img class="fx-pic" src="../assets/play-mirror-ball-1.jpg" width="640" height="400" loading="lazy" alt="A drawn stage: spots of white light on steps and pars lit dim blue"><button type="button" class="fx-try" data-play="../assets/play-fx-1.html" data-fx="mirror-ball" aria-label="Try Mirror Ball">&#9654; Try it</button><figcaption><h3>Mirror Ball</h3><p>Hang the ball in front, overhead or upstage, and turn it.</p></figcaption></figure>
</div>

## What we're working on

These aren't in 0.7 or in the download, and they may still change. Play with them in the drawing below. It isn't the app.

| Idea | What it does |
|---|---|
| **Throw** | A ball of light flies from a performer to a target, and the lights it passes come up. |
| **Bounce** | One beam goes from light to light on the beat. |
| **Shadow** | Say how tall a performer's shadow should be, and it gives the mark to stand on. |
| **Rewind** | The last few seconds of light run backwards, freeze, stutter or echo. |
| **Voices** | Whoever is singing is lit. |

<figure class="fx-play" id="play-next"><button type="button" data-play="../assets/play-next-1.html"><img src="../assets/play-next-1.jpg" width="1040" height="560" loading="lazy" alt="A drawn stage: four orange beams meet on a ball of light in the air, and the pars near it glow"><span>&#9654; Play with all five</span></button></figure>

<script>(function(){
var v=[].slice.call(document.querySelectorAll("video.fx")),c=navigator.connection;
var still=(window.matchMedia&&matchMedia("(prefers-reduced-motion: reduce)").matches)||(c&&c.saveData)||!("IntersectionObserver" in window);
if(still){v.forEach(function(x){x.controls=true});return}
var o=new IntersectionObserver(function(es){es.forEach(function(e){
if(e.isIntersecting){var p=e.target.play();if(p)p.catch(function(x){if(x.name=="NotAllowedError")e.target.controls=true})}else e.target.pause()})},{threshold:.35});
v.forEach(function(x){o.observe(x)})})();
(function(){var f=[];
function frame(b,t){var i=document.createElement("iframe");i.title=t;i.src=b.dataset.play+(b.dataset.fx?"?p="+b.dataset.fx:"");f.push(i);return i}
document.querySelectorAll(".fx-play button").forEach(function(b){b.onclick=function(){var i=frame(b,b.textContent.slice(2));b.replaceWith(i);i.focus()}});
document.querySelectorAll(".fx-try").forEach(function(b){var g=b.parentNode,v=g.querySelector("video"),h=b.innerHTML,l=b.getAttribute("aria-label");
b.fxClose=function(){g.querySelector("iframe").remove();g.classList.remove("fx-open");b.innerHTML=h;b.setAttribute("aria-label",l);if(v&&!v.controls)v.play().catch(function(){})};
b.onclick=function(){if(g.classList.contains("fx-open")){b.fxClose();b.focus({preventScroll:true});g.scrollIntoView({block:"nearest"});return}
document.querySelectorAll(".fx-open .fx-try").forEach(function(o){o.fxClose()});
g.classList.add("fx-open");if(v)v.pause();g.insertBefore(frame(b,l),g.firstChild);b.textContent="Close";b.setAttribute("aria-label","Close "+l.slice(4));g.scrollIntoView({block:"start"})}});
addEventListener("message",function(e){f.forEach(function(i){if(i.contentWindow&&e.source==i.contentWindow&&e.data.qcPlay)i.style.height=e.data.qcPlay+"px"})})})();</script>
