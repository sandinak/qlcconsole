---
slug: effects
title: Effects
menu_order: 9
parent: features
match_parent: yes
toc: yes
---
An effect moves, colours or flickers a group of lights for you. In
qlcconsole they come from four places, and one look can mix them.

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
.fx-kinds{grid-template-columns:repeat(auto-fit,minmax(min(100%,300px),1fr))}@media(min-width:1100px){.fx-kinds{grid-template-columns:1fr 1fr}}
.fx-kinds h3 a{color:#f1efe9}.fx-kinds figure:focus-within{outline:3px solid #ff9f2e}.fx-kinds h3 a::after{content:"";position:absolute;inset:0}
</style>

<div class="fx-grid fx-kinds">
<figure><video class="fx" width="640" height="400" muted loop playsinline preload="none" poster="../assets/fx-stage-shape-1.jpg" aria-label="Stage Shape playing"><source src="../assets/fx-stage-shape-1.mp4" type="video/mp4"></video><figcaption><h3><a href="/features/effects/built-in/">Built-in effects</a></h3><p>More than 70 made for qlcconsole. They know where your lights stand and where you aimed them.</p></figcaption></figure>
<figure><video class="fx" width="640" height="400" muted loop playsinline preload="none" poster="../assets/fx-rgb-balls-1.jpg" aria-label="Balls playing"><source src="../assets/fx-rgb-balls-1.mp4" type="video/mp4"></video><figcaption><h3><a href="/features/effects/qlc-rgb-scripts/">QLC+ RGB scripts</a></h3><p>38 patterns for pixel grids, written by the people of QLC+.</p></figcaption></figure>
<figure><video class="fx" width="640" height="400" muted loop playsinline preload="none" poster="../assets/fx-wled-pacifica-1.jpg" aria-label="Pacifica playing"><source src="../assets/fx-wled-pacifica-1.mp4" type="video/mp4"></video><figcaption><h3><a href="/features/effects/wled-effects/">WLED effects</a></h3><p>160 of them. A WLED runs its own, and your other lights play along.</p></figcaption></figure>
<figure><img class="fx-pic" src="../assets/play-own-1.jpg" width="1040" height="560" loading="lazy" alt="A row of twelve lights, and the short script that makes them swell"><figcaption><h3><a href="/features/effects/build-your-own/">Build your own effects</a></h3><p>Shape one of these and keep it, or write a new one.</p></figcaption></figure>
</div>

Every one of those pages has effects to **try in your browser**. The user guide
has the built-in ones with every setting, and how to use all four kinds: [Effects](../../../docs/features/effects.md).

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
