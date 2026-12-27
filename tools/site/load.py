#!/usr/bin/env python3
#
# Loads what tools/site/build.py made into the qlcconsole.org WordPress with
# WP-CLI. Runs ON THE SERVER, as root (it runs WP-CLI as the web user):
#
#   sudo python3 load.py DIR        # DIR holds site.json and img/<repo paths>
#
# Every step can be re-run: pages and posts are matched by slug and updated,
# pictures by file name. WP_CLI (default ~branson/bin/wp-cli.phar) is copied
# to a temporary file the web user can read, for the run only.

import hashlib, json, os, re, shutil, subprocess, sys, tempfile
from html import escape

# The top bar and the footer are ours (the design is tools/site/DESIGN.md):
# the menus are written here, not the theme's page list, so the bar keeps
# its order and a new page stays off it until it is added below.
# Simple at the top, detail deeper (the owner's rule, 2026-12-22): a menu
# lists a few groups, and a group's third field is its submenu, which flies
# out beside it (on a phone it unfolds under it). A product or topic goes in
# a submenu, never straight in a menu. Features follows the order a show
# gets made: rig, patch, cues, GO.
_COURSE = "https://sandinak.github.io/qlcconsole/"
_BOARD = "/features/control-surfaces/"
NAV = [
    ("Features", "/features/", [
        ("Plan the rig", "/features/the-rig/", [
            ("Lighting Studio", "/features/the-rig/#the-lighting-studio"),
            ("Rig Overview", "/features/rig-overview/"),
            ("Focus from the stage", "/features/the-rig/#focus-from-the-stage"),
            ("Venues and touring", "/features/the-rig/#venues-house-rig-and-tour-package")]),
        ("Patch and connect", "/features/patching/", [
            ("Connections and show control", "/features/patching/#connections-devices-and-show-control"),
            ("Patch list and labels", "/features/patching/#the-patch-list-and-labels"),
            ("WLED and candles", "/features/patching/#wled-and-hand-held-candles"),
            ("Power management", "/features/power-management/")]),
        ("Build the show", "/features/cue-lists/", [
            ("Show Tree", "/features/cue-lists/#the-show-tree-the-show-as-cues"),
            ("Build and the Workbench", "/features/cue-lists/#build-and-the-workbench"),
            ("Songs on the Timeline", "/features/songs-on-the-timeline/")]),
        ("Run the show", "/features/running-the-show/", [
            ("Run and the Cue Runner", "/features/cue-lists/#run-and-the-cue-runner"),
            ("Safe to run", "/features/running-the-show/#safe-to-run"),
            ("Spotters and hazards", "/features/spotters-and-hazards/"),
            ("Game controllers", "/features/running-the-show/#run-the-show-from-a-game-controller"),
            ("Follow spot", "/features/running-the-show/#the-follow-spot"),
            ("Performance", "/features/performance/")]),
        ("Built on QLC+ 4", "/features/qlc-plus/", [
            ("Three views", "/features/qlc-plus/#three-views-classic-qlc-qlcconsole-everything")]),
        ("Gallery", "/features/gallery/", [
            ("Example shows", "/features/examples/"),
            ("Made for your kind of show", "/features/made-for/")]),
        ("Every feature", "/features/every-feature/")]),
    ("Hardware", "/hardware/", [
        ("Computers", "/hardware/computers/", [
            ("Mac", "/hardware/computers/#mac"),
            ("Windows", "/hardware/computers/#windows"),
            ("Linux", "/hardware/computers/#linux"),
            ("Raspberry Pi", "/hardware/computers/#raspberry-pi"),
            ("Phones and tablets", "/hardware/computers/#phones-and-tablets"),
            ("Performance", "/features/performance/")]),
        ("Fixtures", "/hardware/fixture-definitions/", [
            ("Where definitions come from", "/hardware/fixture-definitions/#where-definitions-come-from"),
            ("Make or fix a definition", "/hardware/fixture-definitions/#make-or-fix-a-definition"),
            ("Keep them up to date", "/hardware/fixture-definitions/#keep-them-up-to-date"),
            ("Your inventory", "/hardware/fixture-definitions/#your-inventory")]),
        ("DMX out", "/hardware/#dmx-out", [
            ("Art-Net and sACN nodes", "/features/art-net-nodes/"),
            ("USB DMX interfaces", "/features/usb-dmx/"),
            ("OLA bridges", "/features/ola/"),
            ("WLED", "/features/wled/")]),
        ("Control surfaces", _BOARD, [
            ("Which board for which job", "/features/which-board/"),
            ("Behringer X-Touch", _BOARD + "x-touch/"),
            ("Akai APC40 mkII (legacy)", _BOARD + "apc40-mkii/"),
            ("Akai APC64", _BOARD + "apc64/"),
            ("Akai APC mini mk2", _BOARD + "apc-mini-mk2/"),
            ("Akai LPD8", _BOARD + "lpd8/"),
            ("iCON P1-M", _BOARD + "icon-p1-m/"),
            ("MaizeDMX", _BOARD + "maizedmx/"),
            ("PMJ Blackout X1", _BOARD + "pmj-black-1/"),
            ("PreSonus FaderPort 2", _BOARD + "faderport-2/")])]),
    ("Learn", "/getting-started/", [
        ("Getting started", "/getting-started/", [
            ("Your first rig", "/getting-started/first-rig/"),
            ("Coming from QLC+ 4", "/getting-started/coming-from-qlc-4/"),
            ("Coming from Eos", "/getting-started/coming-from-eos/"),
            ("Coming from QLab", "/getting-started/coming-from-qlab/"),
            ("Coming from another system", "/getting-started/coming-from/")]),
        ("Course", "/course/", [
            ("Level 0: Lighting concepts", _COURSE + "level-0/"),
            ("Level 1: Basics", _COURSE + "level-1/"),
            ("Level 2: Intermediate", _COURSE + "level-2/"),
            ("Level 3: Advanced", _COURSE + "level-3/"),
            ("Typing the show", _COURSE + "class/2-8/")]),
        ("For teachers", "/getting-started/teachers/"),
        ("Web editor", "/edit/")]),
    ("Guide", "/guide/", []),
    ("Support", "/support/", []),
    ("About", "/about/", [("News", "/about/news/"),
                           ("Privacy", "/about/privacy-policy/"),
                           ("Source code", "https://github.com/sandinak/qlcconsole")]),
]


# A menu name that isn't its page's title, on purpose: a group's short name
# for its area page. build.py stops on any other mismatch.
MENU_SHORT = {
    "/features/the-rig/": "Plan the rig",
    "/features/cue-lists/": "Build the show",
    "/features/running-the-show/": "Run the show",
    "/features/qlc-plus/": "Built on QLC+ 4",
    "/getting-started/": "Learn",
}

def _items(entries):
    out = ""
    for label, href, *sub in entries:
        # The arrow is a button of its own, so a tap or the keyboard opens
        # the submenu and the group's name still goes to its page.
        out += (f'<li class="qh-fly"><a href="{href}">{label}</a>'
                f'<button type="button" class="qh-more" aria-expanded="false" aria-label="More in {label}">'
                f'<span aria-hidden="true">▸</span></button><ul>{_items(sub[0])}</ul></li>'
                if sub else f'<li><a href="{href}">{label}</a></li>')
    return out


def _nav():
    out = []
    for label, href, sub in NAV:
        if sub:
            out.append(f'<li class="qh-sub"><a href="{href}">{label}<span aria-hidden="true"> ▾</span></a><ul>{_items(sub)}</ul></li>')
        else:
            out.append(f'<li><a href="{href}">{label}</a></li>')
    return "".join(out)


HEADER = ("""<style>
.wp-site-blocks>*{margin-block-start:0}
.qh{background:#16181c;color:#f1efe9;font-size:16px;line-height:1.4;position:relative;z-index:50}
.qh *{box-sizing:border-box}
.qh .in{max-width:1240px;margin:0 auto;padding:12px max(5vw,16px);display:flex;align-items:center;gap:16px;flex-wrap:wrap}
.qh a{color:#f1efe9;text-decoration:none}
.qh a:focus-visible,.qh button:focus-visible{outline:3px solid #ff9f2e;outline-offset:2px;border-radius:6px}
.qh .brand{display:flex;align-items:center;gap:10px;font-weight:800;font-size:19px;margin-right:auto}
.qh .brand img{width:36px;height:36px;border-radius:8px}
.qh nav>ul{list-style:none;margin:0;padding:0;display:flex;align-items:center;gap:2px;flex-wrap:wrap}
.qh li{position:relative;margin:0}
.qh nav a{display:block;padding:10px 12px;border-radius:8px;font-weight:500}
.qh nav a:hover{background:#2a2d33}
.qh .qh-sub>ul{display:none;position:absolute;left:0;top:100%;min-width:230px;list-style:none;margin:0;padding:6px;background:#202328;border:1px solid #33373e;border-radius:10px;box-shadow:0 18px 40px -12px rgba(0,0,0,.6)}
.qh .qh-sub:hover>ul,.qh .qh-sub:focus-within>ul{display:block}
.qh .qh-fly{display:flex;align-items:stretch}
.qh .qh-fly>a{flex:1}
.qh .qh-more{background:none;border:0;color:#b4b7bd;font:inherit;padding:0 12px;border-radius:8px;cursor:pointer}
.qh .qh-more:hover{background:#2a2d33;color:#f1efe9}
.qh .qh-fly>ul{display:none;list-style:none;margin:0;padding:6px}
.qh .qh-fly.on>ul{display:block}
@media(min-width:901px){
 .qh .qh-fly>ul{position:absolute;left:100%;top:-7px;width:max-content;max-width:290px;min-width:190px;background:#202328;border:1px solid #33373e;border-radius:10px;box-shadow:0 18px 40px -12px rgba(0,0,0,.6)}
 .qh .qh-fly.flip>ul{left:auto;right:100%}
 .qh .qh-fly.flip>.qh-more span{display:inline-block;transform:rotate(180deg)}
 .qh .qh-fly.on>a{background:#2a2d33}
}
.qh .dl{background:#ff9f2e;color:#1b1206!important;font-weight:800!important;margin-left:8px}
.qh .dl:hover{background:#ffb257!important}
.qh .menu{display:none;background:none;border:1px solid #3a3e45;color:#f1efe9;border-radius:8px;padding:8px 14px;font:inherit;cursor:pointer}
@media(max-width:900px){
 .qh.js .menu{display:block}
 .qh nav{width:100%}
 .qh.js nav{display:none}.qh.js.open nav{display:block}
 .qh nav>ul{flex-direction:column;align-items:stretch}
 .qh .qh-sub>ul{display:block;position:static;border:0;box-shadow:none;background:none;padding:0 0 0 14px}
 .qh .qh-sub>a span{display:none}
 .qh .qh-fly{flex-wrap:wrap}
 .qh .qh-more{min-width:48px;min-height:44px}
 .qh .qh-fly.on>.qh-more span{display:inline-block;transform:rotate(90deg)}
 .qh .qh-fly>ul{flex-basis:100%;margin:0 0 4px 12px;padding:0 0 0 6px;border-left:1px solid #33373e}
 .qh .dl{margin:8px 0 0;text-align:center}
}
.qband{background:#16181c;color:#f1efe9;position:relative;max-width:none!important;margin:0 calc(50% - 50vw) clamp(28px,4vw,44px)!important;border-top:1px solid #2a2d33;font-family:inherit}
.qband::after{content:"";position:absolute;left:0;right:0;bottom:0;height:3px;background:linear-gradient(90deg,#ff9f2e 0,#ff9f2e 120px,transparent 120px)}
.qband-in{max-width:var(--wp--style--global--content-size,760px);margin:0 auto;padding:clamp(28px,4vw,48px) max(var(--wp--style--root--padding-left,16px),16px) clamp(30px,4vw,52px)}
.qband .crumbs{font-size:14px;line-height:1.5;color:#b4b7bd;margin:0 0 12px;font-weight:600;letter-spacing:.02em}
.qband .crumbs a{color:#b4b7bd;text-decoration:none}
.qband .crumbs a:hover{color:#f1efe9;text-decoration:underline}
.qband .crumbs span{color:#ff9f2e;margin:0 .35em}
.qband h1{color:#f1efe9;font-size:clamp(30px,4.4vw,50px);line-height:1.08;font-weight:800;letter-spacing:-.01em;margin:0}
.qband .lede{font-size:clamp(17px,1.5vw,20px);line-height:1.55;color:#b4b7bd;margin:.7em 0 0;max-width:38em}
.qband .lede a{color:#ffb257}
.qband .lede b,.qband .lede strong{color:#f1efe9}
.qband a:focus-visible{outline:3px solid #ff9f2e;outline-offset:2px;border-radius:4px}
body:not(.home) .wp-block-post-content>h2,body:not(.home) .qc-guide h2{position:relative;padding-left:16px}
body:not(.home) .wp-block-post-content>h2::before,body:not(.home) .qc-guide h2::before{content:"";position:absolute;left:0;top:.18em;bottom:.18em;width:4px;border-radius:2px;background:#ff9f2e}
body:not(.home) .wp-block-post-content table:not(.qc-roles) th{background:#f4f4f2}
/* the front page's first band sits right under the menu (its style tag, not the band, came first, so the theme spaced the band off) */
.wp-block-post-content>.qx{margin-block-start:0}
/* the reading area: long code and wide tables scroll in their own box, never the page */
.wp-block-post-content pre{overflow-x:auto;max-width:100%}
.wp-block-post-content img{max-width:100%;height:auto}
/* and nothing in it can widen the page (Chrome lets a block table's rows do so) */
.wp-block-post-content{overflow-x:clip}
.wp-block-post-content p>code,.wp-block-post-content li>code{overflow-wrap:anywhere}
.wp-block-post-content pre{background:#f4f4f2;border:1px solid #e4e4e0;border-radius:8px;padding:.8em 1em}
.qc-roles-wrap{max-width:100%;contain:paint}
.qc-tscroll{overflow-x:auto;max-width:var(--wp--style--global--content-size,760px);margin:1em auto;contain:paint;
 background:linear-gradient(90deg,#fff 30%,rgba(255,255,255,0)) left/40px 100% no-repeat local,linear-gradient(270deg,#fff 30%,rgba(255,255,255,0)) right/40px 100% no-repeat local,
 radial-gradient(farthest-side at 0 50%,rgba(0,0,0,.32),transparent) left/16px 100% no-repeat scroll,radial-gradient(farthest-side at 100% 50%,rgba(0,0,0,.32),transparent) right/16px 100% no-repeat scroll}
.wp-block-post-content .qc-tscroll>table{margin:0!important;max-width:none!important;display:table;overflow:visible}
@media(max-width:700px){.qc-tscroll th,.qc-tscroll td{min-width:7.5em}.qc-tscroll td:first-child,.qc-tscroll th:first-child{min-width:6em}}
.qlc-fb input,.qlc-fb textarea,.qlc-fb select{max-width:100%;box-sizing:border-box;font:inherit;padding:.45em .6em;border:1px solid #c9ccd1;border-radius:8px}
.qlc-fb textarea{width:100%}
.qlc-fb fieldset{border:1px solid #e3e5e8;border-radius:10px;padding:.6em 1em}
.qlc-fb input[type=radio]{padding:0;accent-color:#ff9f2e}
.qlc-fb button,.qlc-fb input[type=submit]{background:#ff9f2e;color:#1b1206;border:0;border-radius:999px;padding:.6em 1.4em;font-weight:700;cursor:pointer}
/* the help's tables: room between columns and a line between rows */
.qc-guide td,.qc-guide th{padding:.45em .75em;border-bottom:1px solid #e3e5e8;vertical-align:top}
/* a guide's small headings read as headings */
.wp-block-post-content h3{font-weight:700}
.qc-guide h3{font-size:1.3em}
/* a table wider than a phone says so (the script marks it) */
.qc-tscroll.more::before,.qc-roles-wrap.more::before{content:"Swipe sideways for more →";position:sticky;left:0;display:block;font-size:13px;font-weight:600;color:#a35a00;padding:.2em 0 .4em}
.qc-guide h4,.wp-block-post-content h4{font-size:1.12em;font-weight:700;margin:1.5em 0 .4em}
.qc-guide h5,.qc-guide h6{font-size:1em;font-weight:700;margin:1.3em 0 .3em}
/* gallery captions under their picture, not over it (on a phone they covered it) */
.wp-block-gallery.has-nested-images figure.wp-block-image{flex-direction:column;align-items:stretch}
.wp-block-gallery.has-nested-images figure.wp-block-image figcaption{position:static;background:none;color:inherit;max-height:none;overflow:visible;text-shadow:none;padding:.35em 0 0;font-size:13px;line-height:1.35;text-align:left}
.wp-block-gallery.has-nested-images figure.wp-block-image:has(figcaption):before{display:none}
/* in the News list each post keeps the theme's linked title; its band is just its opening line */
.wp-block-query .qband{background:none;color:inherit;margin:0 auto 1em!important;max-width:var(--wp--style--global--content-size,760px)!important;border:0}
.wp-block-query .qband::after,.wp-block-query .qband h1,.wp-block-query .qband .crumbs{display:none}
.wp-block-query .qband-in{padding:0;max-width:none}
.wp-block-query .qband .lede{color:#4f545c;margin:0}
.wp-block-query .qband .lede a{color:inherit}
.wp-block-query .qband .lede b,.wp-block-query .qband .lede strong{color:inherit}
@media print{.qh,.qf{display:none!important}.qband{background:#fff!important;border:0;margin:0 0 16px!important}.qband *{color:#000!important}.qband::after{display:none}.wp-block-post-content>h2::before,.qc-guide h2::before{background:#000!important}}
</style>
<header class="qh" id="qh"><div class="in">
<a class="brand" href="/"><img src="{{LOGO}}" alt="" width="36" height="36">qlcconsole</a>
<button class="menu" type="button" aria-expanded="false" aria-controls="qh-nav">Menu</button>
<nav id="qh-nav" aria-label="Main"><ul>""" + _nav() + """<li><a class="dl" href="/download/">Download</a></li></ul></nav>
</div></header>
<script>(function(){var h=document.getElementById("qh");h.classList.add("js");var b=h.querySelector(".menu");
b.addEventListener("click",function(){var o=h.classList.toggle("open");b.setAttribute("aria-expanded",o)});
/* The submenus: a mouse opens one by resting on its group; a tap, or Enter
   on the arrow, opens and closes it; Escape closes it. One open at a time. */
var F=[].slice.call(h.querySelectorAll(".qh-fly")),wide=matchMedia("(min-width:901px)");
function set(f,on){f.classList.toggle("on",on);f.querySelector(".qh-more").setAttribute("aria-expanded",on);
if(on)f.classList.toggle("flip",wide.matches&&f.getBoundingClientRect().right+f.lastElementChild.offsetWidth>document.documentElement.clientWidth);}
function only(f){F.forEach(function(x){set(x,x===f)});}
F.forEach(function(f){
f.addEventListener("pointerenter",function(e){if(e.pointerType==="mouse"&&wide.matches)only(f);});
f.addEventListener("pointerleave",function(e){if(e.pointerType==="mouse"&&wide.matches)set(f,false);});
f.querySelector(".qh-more").addEventListener("click",function(e){
if(e.detail&&e.pointerType==="mouse"&&wide.matches)return;
if(f.classList.contains("on"))set(f,false);else only(f);});
f.addEventListener("keydown",function(e){if(e.key==="Escape"&&f.classList.contains("on")){set(f,false);f.querySelector(".qh-more").focus();}});});
/* Tables wider than the screen get a "swipe" line. */
function wide2(){[].forEach.call(document.querySelectorAll(".qc-tscroll,.qc-roles-wrap"),function(w){w.classList.toggle("more",w.scrollWidth>w.clientWidth+2);});}
addEventListener("load",wide2);addEventListener("resize",wide2);
/* A top menu stays open while focus is in it (keyboard): resting on another
   one moves focus off the first, so two never show at once. */
[].forEach.call(h.querySelectorAll(".qh-sub"),function(t){t.addEventListener("pointerenter",function(e){
var a=document.activeElement;if(e.pointerType==="mouse"&&a&&h.contains(a)&&!t.contains(a)){a.blur();only(null);}});});
h.addEventListener("focusout",function(e){if(wide.matches&&!h.contains(e.relatedTarget))only(null);});
})();</script>""")

FOOTER = """<style>
.qf{background:#16181c;color:#b4b7bd;font-size:15px;line-height:1.5;margin-top:0}
.qf *{box-sizing:border-box}
.qf .in{max-width:1240px;margin:0 auto;padding:clamp(40px,5vw,72px) max(5vw,16px);display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:28px}
.qf h2{color:#f1efe9;font-size:15px;margin:0 0 10px;font-weight:800}
.qf ul{list-style:none;margin:0;padding:0}
.qf li{margin:6px 0}
.qf a{color:#b4b7bd;text-decoration:none}
.qf a:hover{color:#f1efe9;text-decoration:underline}
.qf a:focus-visible{outline:3px solid #ff9f2e;outline-offset:2px}
.qf .legal{grid-column:1/-1;border-top:1px solid #2e3238;padding-top:20px;margin:0}
@media(max-width:700px){.qf .in{grid-template-columns:minmax(0,1fr) minmax(0,1fr)}}
</style>
<footer class="qf"><div class="in">
<div><h2>Product</h2><ul><li><a href="/features/">Features</a></li><li><a href="/features/every-feature/">Every feature</a></li><li><a href="/features/gallery/">Gallery</a></li><li><a href="/hardware/">Hardware</a></li><li><a href="/download/">Download</a></li></ul></div>
<div><h2>Learn</h2><ul><li><a href="/getting-started/">Getting started</a></li><li><a href="/guide/">User guide</a></li><li><a href="/features/examples/">Example shows</a></li><li><a href="/getting-started/coming-from/">Coming from another system</a></li></ul></div>
<div><h2>Teach</h2><ul><li><a href="/getting-started/teachers/">For teachers</a></li><li><a href="/course/">The course</a></li><li><a href="/edit/">Web editor</a></li><li><a href="/about/privacy-policy/">Privacy</a></li></ul></div>
<div><h2>Project</h2><ul><li><a href="/about/news/">News</a></li><li><a href="/support/">Support</a></li><li><a href="/about/">About</a></li><li><a href="https://github.com/sandinak/qlcconsole">Source code</a></li></ul></div>
<p class="legal">qlcconsole is a fork of <a href="https://www.qlcplus.org/">QLC+</a>, maintained by one person, and is not affiliated with the QLC+ project. Free software under the Apache 2.0 licence.</p>
</div></footer>
<style>
.qz-on{cursor:zoom-in}
.qz{position:fixed;inset:0;z-index:100001;background:rgba(10,11,13,.92);display:flex;flex-direction:column;align-items:center;justify-content:center;padding:clamp(12px,3vw,40px);cursor:zoom-out}
.qz img,.qz video{max-width:100%;max-height:calc(100% - 3em);width:auto;height:auto;object-fit:contain;border-radius:6px;box-shadow:0 10px 40px rgba(0,0,0,.5);background:#16181c}
.qz video{cursor:default}
.qz p{color:#f1efe9;font:15px/1.4 Manrope,system-ui,sans-serif;margin:.8em 0 0;max-width:70ch;text-align:center}
.qz button{position:absolute;top:12px;right:12px;font:700 15px Manrope,system-ui,sans-serif;background:#ff9f2e;color:#1b1206;border:0;border-radius:6px;padding:.5em .9em;cursor:pointer}
.qz button:focus-visible{outline:3px solid #fff;outline-offset:2px}
</style>
<script>
/* Every picture in a page opens larger on a click (or Enter), as the
   gallery's do: content pictures that aren't already a link, and links
   straight to a picture file (news thumbnails). Cmd/Ctrl-click on such a
   link still opens it in a tab. Header, footer and the gallery's own
   lightbox are left alone. A video marked data-zoom (the home page's
   hero) opens the same way, playing large with its controls from where
   it was; the small one waits and carries on when it closes. */
(function(){
  var last=null;
  function open(src,alt,from){
    var o=document.createElement('div');o.className='qz';o.setAttribute('role','dialog');o.setAttribute('aria-modal','true');
    o.setAttribute('aria-label',alt||(from?'Video':'Picture'));
    var b=document.createElement('button');b.type='button';b.textContent='Close';
    var i,wasPlaying=false;
    if(from){
      wasPlaying=!from.paused;from.pause();
      i=document.createElement('video');i.src=src;i.controls=true;i.muted=true;i.loop=true;i.playsInline=true;
      if(from.poster)i.poster=from.poster;
      i.addEventListener('loadedmetadata',function(){try{i.currentTime=from.currentTime;}catch(e){}});
      if(!(window.matchMedia&&matchMedia('(prefers-reduced-motion: reduce)').matches)){i.autoplay=true;}
      i.addEventListener('click',function(e){e.stopPropagation();});
    }else{i=document.createElement('img');i.src=src;i.alt=alt||'';}
    o.appendChild(b);o.appendChild(i);
    if(alt){var c=document.createElement('p');c.textContent=alt;o.appendChild(c);}
    function close(){
      if(from){try{from.currentTime=i.currentTime;}catch(e){}i.pause();if(wasPlaying)from.play();}
      o.remove();document.removeEventListener('keydown',key);if(last)last.focus();}
    function key(e){if(e.key==='Escape')close();if(e.key==='Tab'){e.preventDefault();(from&&document.activeElement===b?i:b).focus();}}
    o.addEventListener('click',close);document.addEventListener('keydown',key);
    document.body.appendChild(o);b.focus();
  }
  function skip(el){return el.closest('.qh,.qf,.wp-lightbox-container,.wp-lightbox-overlay,.qz');}
  function ready(){
    document.querySelectorAll('.wp-site-blocks img').forEach(function(im){
      if(skip(im)||im.closest('a'))return;
      im.classList.add('qz-on');im.tabIndex=0;im.setAttribute('role','button');
      var alt=im.getAttribute('alt')||'';
      im.setAttribute('aria-label',(alt?alt+'. ':'')+'Open larger');
      function go(){last=im;open(im.currentSrc||im.src,alt);}
      im.addEventListener('click',go);
      im.addEventListener('keydown',function(e){if(e.key==='Enter'||e.key===' '){e.preventDefault();go();}});
    });
    document.querySelectorAll('.wp-site-blocks video[data-zoom]').forEach(function(v){
      v.classList.add('qz-on');v.tabIndex=0;v.setAttribute('role','button');
      var alt=v.getAttribute('data-zoom')||'';
      v.setAttribute('aria-label',(v.getAttribute('aria-label')||'Video')+'. Open larger');
      function go(){last=v;open(v.currentSrc||v.src,alt,v);}
      v.addEventListener('click',function(e){if(v.controls)return;go();});
      v.addEventListener('keydown',function(e){if(e.key==='Enter'||e.key===' '){e.preventDefault();go();}});
    });
    document.querySelectorAll('.wp-site-blocks a[href]').forEach(function(a){
      if(skip(a)||!/\\.(png|jpe?g|webp|gif)(\\?|$)/i.test(a.getAttribute('href')))return;
      var im=a.querySelector('img');
      a.addEventListener('click',function(e){
        if(e.metaKey||e.ctrlKey||e.shiftKey||e.button!==0)return;
        e.preventDefault();last=a;open(a.href,im?im.getAttribute('alt'):'');
      });
    });
  }
  if(document.readyState==='loading')document.addEventListener('DOMContentLoaded',ready);else ready();
})();
</script>"""

D = sys.argv[1]
SITE = os.environ.get("WP_PATH", "/var/www/sites/qlcconsole.org")
WEBUSER = os.environ.get("WP_USER", "apache")
phar = tempfile.NamedTemporaryFile(suffix=".phar", delete=False)
shutil.copyfile(os.path.expanduser(os.environ.get("WP_CLI", "~branson/bin/wp-cli.phar")), phar.name)
os.chmod(phar.name, 0o755)
WP = ["sudo", "-u", WEBUSER, "php", phar.name, "--path=" + SITE, "--skip-plugins", "--skip-themes"]


def wp(*args):
    # cwd: the web user must be able to enter it, or WP-CLI's own
    # subprocesses (wp rewrite) fail to start.
    r = subprocess.run(WP + list(args), capture_output=True, text=True, cwd=SITE)
    if r.returncode:
        raise SystemExit(f"wp {' '.join(args)} failed:\n{r.stderr}")
    return r.stdout.strip()


try:
    site = json.load(open(os.path.join(D, "site.json")))

    # Our own must-use plugins (tools/site/mu-plugins: the Dashboard's
    # downloads box): copied in as the web user's, so they load with no
    # activating; one we no longer ship is taken out.
    mu = os.path.join(SITE, "wp-content", "mu-plugins")
    os.makedirs(mu, exist_ok=True)
    ours = sorted(f for f in os.listdir(D) if f.startswith("qlcconsole-") and f.endswith(".php"))
    for f in ours:
        shutil.copyfile(os.path.join(D, f), os.path.join(mu, f))
        shutil.chown(os.path.join(mu, f), WEBUSER)
        os.chmod(os.path.join(mu, f), 0o644)
    for f in os.listdir(mu):
        if f.startswith("qlcconsole-") and f.endswith(".php") and f not in ours:
            os.remove(os.path.join(mu, f))
    print("mu-plugins:", ", ".join(ours) or "none")

    wp("option", "update", "timezone_string", "America/New_York")
    wp("option", "update", "blogdescription", "Free DMX lighting software for theatre and schools")
    wp("rewrite", "structure", "/%postname%/", "--hard")

    for name, ptype in (("hello-world", "post"), ("sample-page", "page")):
        for i in wp("post", "list", f"--post_type={ptype}", f"--name={name}", "--field=ID", "--post_status=any").split():
            wp("post", "delete", i, "--force")

    # --- pictures
    att = {}
    # A picture is found by its name, and used only if the file the site
    # holds is the same as ours (sha1): a picture changed under the same
    # name (a redrawn board) goes up as NAME-<sha1 prefix>, so an old copy
    # is never shown in its place. The old one stays in the media library.
    for rp in site["images"]:
        name = os.path.splitext(os.path.basename(rp))[0]
        local = os.path.join(D, "img", rp)
        with open(local, "rb") as f:
            sha = hashlib.sha1(f.read()).hexdigest()
        aid = None
        for cand in (name, f"{name}-{sha[:8]}"):
            # By title too: WordPress gives an attachment a slug of its own when
            # the name is taken by another kind of post (the footer template part).
            ids = (wp("post", "list", "--post_type=attachment", f"--name={cand}", "--field=ID").split()
                   + wp("post", "list", "--post_type=attachment", f"--title={cand}", "--field=ID").split())
            for i in dict.fromkeys(ids):
                if wp("eval", f"echo sha1_file(wp_get_original_image_path({int(i)}) ?: get_attached_file({int(i)}));") == sha:
                    aid = i
                    break
            if aid:
                break
        if aid is None:
            taken = (wp("post", "list", "--post_type=attachment", f"--name={name}", "--field=ID").split()
                     + wp("post", "list", "--post_type=attachment", f"--title={name}", "--field=ID").split())
            title = f"{name}-{sha[:8]}" if taken else name
            tmp = os.path.join(tempfile.mkdtemp(), title + os.path.splitext(rp)[1])
            shutil.copyfile(local, tmp)
            os.chmod(os.path.dirname(tmp), 0o755)
            os.chmod(tmp, 0o644)
            aid = wp("media", "import", tmp, "--porcelain", f"--title={title}")
            shutil.rmtree(os.path.dirname(tmp))
            print("picture", title, "(new)" if not taken else "(changed: uploaded under a new name)")
        urls = json.loads(wp("eval", f"echo json_encode([wp_get_attachment_url({int(aid)}), "
                                     f"wp_get_attachment_image_url({int(aid)}, 'large')]);"))
        att[rp] = {"id": int(aid), "url": urls[0], "large": urls[1] or urls[0]}
    print(len(att), "pictures")

    def fill(html):
        return re.sub(r"\{\{IMG:([^}]+)\}\}", lambda m: att[m.group(1)]["url"], html)

    def gallery_blocks(groups):
        out = []
        for g in groups:
            out.append(f'<!-- wp:heading -->\n<h2 class="wp-block-heading">{escape(g["title"])}</h2>\n<!-- /wp:heading -->')
            out.append('<!-- wp:gallery {"columns":2,"linkTo":"none","sizeSlug":"large"} -->\n'
                       '<figure class="wp-block-gallery has-nested-images columns-2 is-cropped">')
            for it in g["items"]:
                a = att[it["path"]]
                cap = escape(it["caption"])
                out.append(f'<!-- wp:image {{"lightbox":{{"enabled":true}},"id":{a["id"]},"sizeSlug":"large","linkDestination":"none"}} -->\n'
                           f'<figure class="wp-block-image size-large"><img src="{a["large"]}" alt="{cap}" class="wp-image-{a["id"]}"/>'
                           f'<figcaption class="wp-element-caption">{cap}</figcaption></figure>\n<!-- /wp:image -->')
            out.append("</figure>\n<!-- /wp:gallery -->")
        return "\n\n".join(out)

    def upsert(ptype, slug, title, content, extra, parent_id=None):
        with tempfile.NamedTemporaryFile("w", suffix=".html", delete=False) as f:
            f.write(content)
        os.chmod(f.name, 0o644)
        # A guide page is found by its name under its parent: the guide has
        # several pages of one name (show-tree/tracking, ...) in different places.
        where = [f"--post_parent={parent_id}"] if parent_id is not None else []
        ids = wp("post", "list", f"--post_type={ptype}", f"--name={slug}", "--field=ID", "--post_status=any", *where).split()
        common = [f"--post_title={title}", "--post_status=publish", "--comment_status=closed", "--ping_status=closed"] + extra
        if ids:
            wp("post", "update", ids[0], f.name, *common)
        else:
            ids = [wp("post", "create", f.name, f"--post_type={ptype}", f"--post_name={slug}", "--porcelain", *common)]
        os.remove(f.name)
        return ids[0]

    def put_template(ptype, name, title, content, area=None):
        """Our own template or template part for the active theme, made or
        updated in place: it overrides the theme's file of that name."""
        terms = "'tax_input'=>['wp_theme'=>[get_stylesheet()]" + (",'wp_template_part_area'=>[%s]" % json.dumps(area) if area else "") + "],"
        php = ("$c = " + json.dumps(content, ensure_ascii=False) + ";"
               "$q = get_posts(['post_type'=>%s,'name'=>%s,'post_status'=>'any','numberposts'=>1," % (json.dumps(ptype), json.dumps(name)) +
               "'tax_query'=>[['taxonomy'=>'wp_theme','field'=>'name','terms'=>get_stylesheet()]]]);"
               "$a = ['post_type'=>%s,'post_name'=>%s,'post_title'=>%s," % (json.dumps(ptype), json.dumps(name), json.dumps(title)) +
               "'post_status'=>'publish','post_content'=>$c," + terms + "];"
               "if ($q) { $a['ID'] = $q[0]->ID; }"
               "$id = wp_insert_post(wp_slash($a), true);"
               "if (is_wp_error($id)) { fwrite(STDERR, $id->get_error_message()); exit(1); }"
               "wp_set_object_terms($id, get_stylesheet(), 'wp_theme');"
               + ("wp_set_object_terms($id, %s, 'wp_template_part_area');" % json.dumps(area) if area else "") +
               "echo $id;")
        return wp("eval", php)

    page_ids = {}
    # Parents first, so a child's parent has an ID; no parent puts it back on
    # the top bar.
    # A page is known by its key (its slug, or a guide page's whole path,
    # guide/show-tree/tracking); parents are made before their children.
    keyed = {p.get("key", p["slug"]): p for p in site["pages"]}

    def depth(p):
        return 0 if not p.get("parent") else 1 + depth(keyed[p["parent"]])

    for p in sorted(site["pages"], key=depth):
        content = fill(p["content"])
        if p.get("gallery"):
            content += "\n\n" + gallery_blocks(p["gallery"])
        parent = page_ids[p["parent"]] if p.get("parent") else 0
        key = p.get("key", p["slug"])
        page_ids[key] = upsert("page", p["slug"], p["title"], content,
                               [f"--menu_order={p['menu_order']}", f"--post_parent={parent}"],
                               parent if p.get("match_parent") else None)
        print("page", key)

    cats, post_ids = {}, {}
    for p in site["posts"]:
        c = p["category"]
        if c not in cats:
            found = wp("term", "list", "category", f"--name={c}", "--field=term_id").split()
            cats[c] = found[0] if found else wp("term", "create", "category", c, "--porcelain")
        post_ids[p["slug"]] = upsert("post", p["slug"], p["title"], fill(p["content"]),
               [f"--post_date_gmt={p['date_gmt']}", f"--post_category={cats[c]}"])
        print("post", p["slug"])

    # --- search titles, descriptions and link previews (search.txt), for
    # mu-plugins/qlcconsole-search.php, by page ID.
    search = {}
    for p, i in ([(p, page_ids[p.get("key", p["slug"])]) for p in site["pages"]]
                 + [(p, post_ids[p["slug"]]) for p in site["posts"]]):
        search[i] = {**p["search"], "image": att[p["search"]["image"]]["large"]}
    with tempfile.NamedTemporaryFile("w", suffix=".json", delete=False) as f:
        json.dump(search, f)
    os.chmod(f.name, 0o644)
    wp("eval", f"update_option('qlcconsole_search', json_decode(file_get_contents('{f.name}'), true));")
    os.remove(f.name)
    print("search", len(search), "pages and posts")

    # --- old copies of the guide's Getting started (getting-started-2 and
    # up, one per publish before 2026-12-20) and their pages: to the trash,
    # not deleted. qlcconsole-search.php redirects their addresses.
    every = json.loads(wp("post", "list", "--post_type=page", "--post_status=publish",
                          "--fields=ID,post_name,post_parent", "--format=json"))
    copies = {p["ID"] for p in every if not int(p["post_parent"]) and re.fullmatch(r"getting-started-\d+", p["post_name"])}
    ours_now = {int(i) for i in page_ids.values()}
    old = ([p["ID"] for p in every if int(p["post_parent"]) in copies] + sorted(copies))
    old = [i for i in old if int(i) not in ours_now]
    if old:
        wp("post", "delete", *map(str, old))
        print("old copies of Getting started to the trash:", len(old))

    # --- the site title: lower-case, as the product writes its name.
    wp("option", "update", "blogname", "qlcconsole")

    # --- the logo: header (site logo beside the title) and browser-tab icon.
    # The header part overrides the theme's (twentytwentyfive's header
    # pattern with a site-logo block in front of the title); it is ours, so
    # it is rewritten on every publish.
    if site.get("logo"):
        logo = att[site["logo"]]["id"]
        wp("option", "update", "site_logo", str(logo))
        wp("option", "update", "site_icon", str(logo))
        header = "<!-- wp:html -->\n" + HEADER.replace("{{LOGO}}", escape(att[site["logo"]]["url"])) + "\n<!-- /wp:html -->"
        print("logo", logo, "header part", put_template("wp_template_part", "header", "Header", header, "header"))

    # --- the footer: ours, not the theme's (whose footer is placeholder
    # links: Blog, FAQs, Shop... all to "#").
    footer = "<!-- wp:html -->\n" + FOOTER + "\n<!-- /wp:html -->"
    print("footer part", put_template("wp_template_part", "footer", "Footer", footer, "footer"))

    # --- the News page (the posts page): the theme's template heads it
    # "Blog"; ours says News.
    home_tpl = (
        '<!-- wp:template-part {"slug":"header"} /-->\n'
        '<!-- wp:group {"tagName":"main","layout":{"type":"constrained"}} -->\n'
        '<main class="wp-block-group">'
        '<!-- wp:html -->\n<header class="qband"><div class="qband-in"><nav class="crumbs" aria-label="Breadcrumb">'
        '<a href="/about/">About</a></nav><h1>News</h1>'
        '<p class="lede">One short post for each release: what changed, and whether to update.</p></div></header>\n<!-- /wp:html -->\n'
        '<!-- wp:pattern {"slug":"twentytwentyfive/template-query-loop"} /-->'
        '</main>\n<!-- /wp:group -->\n'
        '<!-- wp:template-part {"slug":"footer"} /-->')
    print("news template", put_template("wp_template", "home", "Blog Home", home_tpl))

    # --- pages and posts: no theme title, since each opens with our dark
    # band holding it (build.py); the reading area below stays the theme's.
    plain = ('<!-- wp:template-part {"slug":"header"} /-->\n'
             '<!-- wp:group {"tagName":"main","layout":{"type":"constrained"}} -->\n'
             '<main class="wp-block-group">'
             '<!-- wp:group {"align":"full","style":{"spacing":{"padding":{"bottom":"var:preset|spacing|60"}}},"layout":{"type":"constrained"}} -->\n'
             '<div class="wp-block-group alignfull" style="padding-bottom:var(--wp--preset--spacing--60)">'
             '<!-- wp:post-content {"align":"full","layout":{"type":"constrained"}} /-->%s</div>\n<!-- /wp:group -->'
             '</main>\n<!-- /wp:group -->\n'
             '<!-- wp:template-part {"slug":"footer"} /-->')
    print("page template", put_template("wp_template", "page", "Pages", plain % ""))
    print("post template", put_template("wp_template", "single", "Single Posts",
                                        plain % '<!-- wp:pattern {"slug":"twentytwentyfive/post-navigation"} /-->'))

    # --- the front page: full-width bands (home.html), no page title.
    front_tpl = ('<!-- wp:template-part {"slug":"header"} /-->\n'
                 '<!-- wp:group {"tagName":"main","align":"full","layout":{"type":"default"}} -->\n'
                 '<main class="wp-block-group alignfull"><!-- wp:post-content {"align":"full","layout":{"type":"default"}} /--></main>\n'
                 '<!-- /wp:group -->\n'
                 '<!-- wp:template-part {"slug":"footer"} /-->')
    print("front page template", put_template("wp_template", "front-page", "Front Page", front_tpl))

    wp("option", "update", "show_on_front", "page")
    wp("option", "update", "page_on_front", page_ids["home"])
    wp("option", "update", "page_for_posts", page_ids["news"])
    wp("option", "update", "default_comment_status", "closed")
    wp("cache", "flush")
    print("DONE")
finally:
    os.remove(phar.name)
