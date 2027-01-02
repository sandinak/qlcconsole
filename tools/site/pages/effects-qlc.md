---
slug: qlc-rgb-scripts
title: QLC+ RGB scripts
menu_order: 2
parent: features/effects
match_parent: yes
toc: no
---
qlcconsole is built on [QLC+](https://www.qlcplus.org/), and its RGB Matrix scripts
come with it: 38 patterns that people in the QLC+ community wrote and shared over the years.
They draw on any grid of lights, from a pixel panel to a wall of pars.

Press **Try it** on any of these. The list in each one has **all 38**, with the
settings their authors gave them.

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

<div class="fx-grid">
<figure id="plasma"><video class="fx" width="640" height="400" muted loop playsinline preload="none" poster="../assets/fx-rgb-plasma-1.jpg" aria-label="Plasma playing"><source src="../assets/fx-rgb-plasma-1.mp4" type="video/mp4"></video><button type="button" class="fx-try" data-play="../assets/play-rgb-1.html" data-fx="plasma" aria-label="Try Plasma">&#9654; Try it</button><figcaption><h3>Plasma</h3><p>Slow colours melt into each other. By Tim Cullingworth and Massimo Callegari.</p></figcaption></figure>
<figure id="balls"><video class="fx" width="640" height="400" muted loop playsinline preload="none" poster="../assets/fx-rgb-balls-1.jpg" aria-label="Balls playing"><source src="../assets/fx-rgb-balls-1.mp4" type="video/mp4"></video><button type="button" class="fx-try" data-play="../assets/play-rgb-1.html" data-fx="balls" aria-label="Try Balls">&#9654; Try it</button><figcaption><h3>Balls</h3><p>Coloured balls bounce off the edges. By Rob Nieuwenhuizen and Tim Cullingworth.</p></figcaption></figure>
<figure id="fireworks"><video class="fx" width="640" height="400" muted loop playsinline preload="none" poster="../assets/fx-rgb-fireworks-1.jpg" aria-label="Fireworks playing"><source src="../assets/fx-rgb-fireworks-1.mp4" type="video/mp4"></video><button type="button" class="fx-try" data-play="../assets/play-rgb-1.html" data-fx="fireworks" aria-label="Try Fireworks">&#9654; Try it</button><figcaption><h3>Fireworks</h3><p>Rockets climb and burst. By Hans-Jürgen Tappe.</p></figcaption></figure>
<figure id="marquee"><video class="fx" width="640" height="400" muted loop playsinline preload="none" poster="../assets/fx-rgb-marquee-1.jpg" aria-label="Marquee playing"><source src="../assets/fx-rgb-marquee-1.mp4" type="video/mp4"></video><button type="button" class="fx-try" data-play="../assets/play-rgb-1.html" data-fx="marquee" aria-label="Try Marquee">&#9654; Try it</button><figcaption><h3>Marquee</h3><p>Bulbs run round the edge, like a theatre sign. By Branson Matheson.</p></figcaption></figure>
<figure id="sinewave"><video class="fx" width="640" height="400" muted loop playsinline preload="none" poster="../assets/fx-rgb-sinewave-1.jpg" aria-label="Sine Wave playing"><source src="../assets/fx-rgb-sinewave-1.mp4" type="video/mp4"></video><button type="button" class="fx-try" data-play="../assets/play-rgb-1.html" data-fx="sinewave" aria-label="Try Sine Wave">&#9654; Try it</button><figcaption><h3>Sine Wave</h3><p>A wave travels across. By Massimo Callegari.</p></figcaption></figure>
<figure id="verticalfall"><video class="fx" width="640" height="400" muted loop playsinline preload="none" poster="../assets/fx-rgb-verticalfall-1.jpg" aria-label="Vertical fall playing"><source src="../assets/fx-rgb-verticalfall-1.mp4" type="video/mp4"></video><button type="button" class="fx-try" data-play="../assets/play-rgb-1.html" data-fx="verticalfall" aria-label="Try Vertical fall">&#9654; Try it</button><figcaption><h3>Vertical fall</h3><p>Streaks fall down the grid. By Massimo Callegari.</p></figcaption></figure>
</div>

The clips are drawn by the scripts themselves, on a wall of 32 by 16 pixels. In
the demos, wide flashes are held to three a second,
so very fast settings play slower.

## In the app

| You want to | So |
|---|---|
| **Play one** | **+ New ▾ ▸ RGB Matrix** in **Build ▸ Effects** (the Everything [view](../../../docs/features/getting-started.md#views)) makes one. Pick the group, the pattern and the colours. |
| **Mix it with other effects** | Drag it from Build ▸ Effects onto the layers in the Workbench. |
| **Keep time with the music** | Let it follow a [speed master](../../../docs/features/effects.md#speed-masters), as the other effects do. |
| **Show words, a picture or sound** | RGB Matrix has Text, Image and Audio Spectrum too. |
| **Use one you wrote for QLC+ 4** | The scripts in your QLC+ folder come across when qlcconsole starts: [Coming from QLC+ 4](/getting-started/coming-from-qlc-4/). |

## Added here

qlcconsole adds 26 more, written the same way: Aurora, Blood Drip, Eyes, Fire,
Lantern, Pacifica, Ribbons, TwinkleFox, Water Flow and others.

Thank you to everyone who wrote one for QLC+. Each script carries its author's name.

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
