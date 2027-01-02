---
slug: build-your-own
title: Build your own effects
menu_order: 4
parent: features/effects
match_parent: yes
toc: yes
---
Start from an effect you like, change it while it plays on your lights, and keep it.
No code needed. If you do like code, an effect is one short script.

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

## Shape one and keep it

1. Open the effect designer: **+ Palette ▸ Effect** in the Show Tree's Library, or
   **+ New** in **Build ▸ Effects** (the Everything [view](../../../docs/features/getting-started.md#views)). On a cue's layer, it's **+ Effect ▾ ▸ Effect Palette…** in the Workbench.
2. Pick an effect, and the lights to **Try on** (a cue's layer has its own). It plays at once, on the rig or in the
   [Rig Overview](/features/rig-overview/).
3. Move its settings until you like it. Nothing in the show changes yet.
4. Keep it:

| Keep it | Where you find it again |
|---|---|
| **Keep on This Layer** | On that one layer of that cue. It's there when you started from a cue's layer. |
| **Save in This Show…** | In this show, for any cue. |
| **Save to My Effects…** | In every show on this computer, marked **mine**. This one is in the Look Editor. |

Yours then sit in the same list as the built-in ones, with a live preview. Each
says what it was based on and how many settings differ.

## Write one

A script gets its lights and the time, and gives back what each light should do. This is a
whole one. Move the sliders, or swap the script.

<figure class="fx-play" id="play-own"><button type="button" data-play="../assets/play-own-1.html"><img src="../assets/play-own-1.jpg" width="1040" height="560" loading="lazy" alt="A row of twelve lights, and the short script that makes them swell"><span>&#9654; Change a script</span></button></figure>

In the app, **Script ▾ ▸ New Script…** in the Look Editor starts one from a template. It's at the
**Advanced** [level](../../../docs/features/getting-started.md#levels). The effects you write play at every level.
The [script reference](/guide/effects/script-api/) has everything a script can read and do.

## Share one

**Today:** **Export…** saves an effect as a file. **Import…** brings it into another
show or another computer.

**Coming in 0.7:** the file also carries the effect's words, drawn path and picture, and an effect
with the same name as one of yours goes beside it.

**Later:** we'd like a place to upload your effects, look up other people's and
download them. It isn't built yet and has no date. If you'd use it, or have an effect you'd put there,
[tell us](/support/).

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
