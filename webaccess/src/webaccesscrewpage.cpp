/*
  Q Light Controller Plus - qlcconsole
  webaccesscrewpage.cpp

  A crew station's phone page (docs/design/CREW_CALLS.md): one
  self-contained document, served at /crew. Phone first. Every word from
  the show goes in with textContent, never as HTML.

  It shows the station's standby as its cue comes up, a "Standing by"
  button the board operator sees on the Run tab, and the GO. Nothing here
  fires anything: a missing acknowledgement never holds GO.

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt

  Unless required by applicable law or agreed to in writing, software
  distributed under the License is distributed on an "AS IS" BASIS,
  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
  See the License for the specific language governing permissions and
  limitations under the License.
*/

#include "webaccesscrew.h"

static const char kPage[] = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<meta name="theme-color" content="#101214">
<title>qlcconsole Crew</title>
<style>
:root{--bg:#101214;--card:#1b1f23;--fg:#eceff1;--dim:#8d99a3;--go:#2e9e4f;--go2:#38c161;--warn:#e0a21b;--stop:#c0392b;--line:#2b3238}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
body{position:relative}
html,body{margin:0;height:100%;background:var(--bg);color:var(--fg);font:18px/1.3 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif}
body{display:flex;flex-direction:column;min-height:100dvh;padding:env(safe-area-inset-top) 16px env(safe-area-inset-bottom)}
header{display:flex;align-items:center;gap:10px;padding:12px 0 6px}
#who{flex:1;min-width:0;font-size:17px;font-weight:700;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
#dot{width:12px;height:12px;border-radius:50%;background:var(--stop);flex:0 0 12px}
#dot.on{background:var(--go2)}
.chip{font-size:13px;font-weight:700;letter-spacing:.06em;padding:3px 9px;border-radius:99px;background:var(--line);color:var(--dim)}
.chip.live{background:#2e7d32;color:#fff}
#scan{display:none;padding-top:12px;color:var(--dim)}
#main{display:none;flex:1;flex-direction:column}
#call{border-radius:16px;padding:14px 16px;margin:4px 0 10px;background:var(--card);border:1px solid var(--line)}
#call b{display:block;font-size:46px;line-height:1.05;letter-spacing:.04em}
#text{font-size:26px;font-weight:700;margin-top:6px;overflow-wrap:anywhere}
#cue{font-size:17px;color:var(--dim);margin-top:4px;overflow-wrap:anywhere}
#call.STANDBY{background:#3a2c05;border-color:var(--warn)}#call.STANDBY b{color:var(--warn)}
#call.GO{background:#10301b;border-color:var(--go2)}#call.GO b{color:var(--go2)}
#moves div{border-radius:16px;padding:12px 16px;margin:0 0 10px;background:#10301b;border:2px solid var(--go2)}
#moves b{display:block;font-size:26px;overflow-wrap:anywhere}
#moves span{color:var(--dim);font-size:15px}
#moves button{display:block;width:100%;min-height:72px;margin-top:10px;border-radius:16px;border:3px solid var(--go2);background:var(--card);color:var(--go2);font:inherit;font-size:26px;font-weight:800}
#moves button:disabled{border-style:dashed;border-color:var(--line);color:var(--dim)}
#main.stale #moves{opacity:.35;filter:grayscale(1)}
h2{font-size:14px;letter-spacing:.08em;color:var(--dim);margin:6px 0}
ul{list-style:none;margin:0 0 10px;padding:0}
li{background:var(--card);border:1px solid var(--line);border-radius:12px;padding:8px 12px;margin-bottom:6px}
li .n{font-weight:700}
li .c{display:block;font-size:15px;color:var(--dim)}
#ack{margin-top:auto;margin-bottom:14px;min-height:30vh;min-height:30dvh;width:100%;border-radius:24px;border:4px solid var(--warn);background:#2a333b;color:var(--warn);font:inherit;font-size:36px;font-weight:800;letter-spacing:.04em}
/* Never off the screen, however many moves wait for their Done above it. */
#ack{position:sticky;bottom:calc(14px + env(safe-area-inset-bottom));z-index:1;flex:0 0 auto}
#ack.done{background:var(--go);border-color:var(--go2);color:#fff}
#ack:disabled{background:var(--card);border-style:dashed;border-color:var(--line);color:var(--dim);font-size:26px}
#nolink{display:none;text-align:center;font-size:22px;font-weight:800;letter-spacing:.06em;color:#fff;background:var(--stop);border-radius:12px;padding:12px 8px;margin:4px 0 8px}
#nolink.show{display:block}
#stale{display:none;font-size:15px;font-weight:700;letter-spacing:.08em;color:var(--dim);padding:0 0 4px}
#main.stale #stale{display:block}
#main.stale #call,#main.stale #up{opacity:.35;filter:grayscale(1)}
#hint{text-align:center;font-size:15px;color:var(--warn);min-height:1.3em;padding-bottom:6px}
#lock{position:fixed;inset:0;background:rgba(10,12,14,.96);display:none;flex-direction:column;justify-content:center;gap:14px;padding:24px}
#lock.show{display:flex}
#lock input{font:inherit;font-size:32px;text-align:center;letter-spacing:.3em;padding:14px;border-radius:14px;border:1px solid var(--line);background:var(--card);color:var(--fg);width:100%}
#lock p{margin:0;text-align:center;color:var(--dim)}
#lock .err{color:var(--warn);min-height:1.3em}
#pinok{font:inherit;font-weight:700;min-height:64px;border-radius:16px;border:1px solid var(--line);background:var(--card);color:var(--fg)}
@media (max-height:700px){#ack{min-height:22vh;min-height:22dvh}#moves div{padding:8px 12px}#moves b{font-size:22px}#moves button{min-height:56px;margin-top:6px}}
@media (min-width:700px){body{max-width:640px;margin:0 auto}}
/* The ready check: laid over the header and the empty call box, so nothing under it moves (a finger may be on
   its way to Standing by). Blue: no state of a cue or a hazard is. Never over a call. */
#ask{position:absolute;z-index:1;left:12px;right:12px;top:calc(env(safe-area-inset-top) + 6px);display:none;flex-direction:column;justify-content:center;gap:8px;padding:10px 14px 12px;border-radius:16px;background:#12304f;border:2px solid #7ab8ff}
#ask.show{display:flex}
#askq{font-size:21px;font-weight:800;line-height:1.15;overflow-wrap:anywhere}
#asky{font:inherit;font-size:24px;font-weight:800;min-height:64px;border-radius:14px;border:0;background:#7ab8ff;color:#06182b}
#in{display:none;font-size:14px;line-height:1.2;font-weight:700;padding:3px 9px;border-radius:99px;background:#12304f;color:#cfe5ff;white-space:nowrap}
</style></head><body>
<div id="ask"><div id="askq"></div><button id="asky" type="button">Yes, I’m in place</button></div>
<div id="nolink">NO LINK — CALLS MAY BE OLD</div>
<header><span id="dot"></span><span id="who">Connecting&hellip;</span><span id="in">✓ In place</span><span class="chip" id="mode">&nbsp;</span></header>
<p id="scan"></p>
<div id="main">
<div id="stale">LAST KNOWN (NO LINK)</div>
<div id="call"><b id="word">NO CALL</b><div id="text"></div><div id="cue"></div></div>
<div id="moves"></div>
<h2 id="uph">COMING UP</h2>
<ul id="up"></ul>
<div id="hint"></div>
<button id="ack" type="button" disabled>No standby</button>
</div>
<div id="lock"><p id="lockwhy">Give the crew PIN to see your calls. (If the console has none set, it must set one first: Settings &#9656; Crew &amp; Phones &#9656; Edit&hellip;)</p>
<input id="pin" type="password" inputmode="numeric" pattern="[0-9]*" maxlength="8" autocomplete="off" placeholder="PIN">
<div class="err" id="pinerr"></div><button id="pinok" type="button">Unlock</button></div>
<script>
(function(){
var $=function(i){return document.getElementById(i)};
var badPair=false,ws=null,st={},retry=500,beatTimer=null,heard=-1;
var QUIET=1500;
function load(k){try{return sessionStorage.getItem(k)}catch(e){return null}}
function save(k,v){try{if(v===null)sessionStorage.removeItem(k);else sessionStorage.setItem(k,v)}catch(e){}}
/* The QR opens /crew?w=<show>&c=<id>&t=<token>: kept for this tab, off the address bar. */
(function(){try{var q=new URLSearchParams(location.search),w=q.get('w'),i=q.get('c'),t=q.get('t');
 if(w&&i&&t){save('crewpair',w+'|'+i+'|'+t);history.replaceState(null,'',location.pathname)}}catch(e){}})();
function send(t){if(ws&&ws.readyState===1)ws.send(t)}
function clear(e){while(e.firstChild)e.removeChild(e.firstChild)}
function el(tag,cls,text){var e=document.createElement(tag);if(cls)e.className=cls;if(text!==undefined)e.textContent=text;return e}
function linked(){return !!ws&&ws.readyState===1&&heard>=0&&performance.now()-heard<QUIET}
function cueWords(c){return c?('cue '+(c.num||'')+(c.name?' '+c.name:'')).trim():''}
function label(){var ok=linked();
 $('nolink').className=ok?'':'show';$('dot').className=ok?'on':'';
 $('main').className=ok?'':'stale';
 $('mode').textContent=ok?(st.mode||''):(st.mode?'WAS '+st.mode:'');$('mode').className=ok&&st.mode==='LIVE'?'chip live':'chip';ask(ok);
 var a=$('ack');
 if(!ok){a.disabled=true;a.className='';a.textContent='NO LINK'}
 else if(st.call==='STANDBY'&&st.acked){a.disabled=true;a.className='done';a.textContent='STANDING BY ✓'}
 else if(st.call==='STANDBY'){a.disabled=false;a.className='';a.textContent='Standing by'}
 else{a.disabled=true;a.className='';a.textContent=st.call==='GO'?'GO':'No standby'}
 [].forEach.call($('moves').querySelectorAll('button'),function(b){b.disabled=!ok})}
/* The ready check (the Run tab's Ready Check): asked until answered, never while there is a call. */
var askedRound=-1;
function ask(ok){var c=st.check,a=!!c&&!c.in&&ok&&!st.locked&&!!st.known&&!st.call;
 $('ask').className=a?'show':'';$('in').style.display=c&&c.in&&ok?'inline':'none';
 if(!a)return;
 /* Down to the foot of the call box, no further. */
 var e=$('ask'),k=$('call');if(k.getBoundingClientRect)e.style.minHeight=Math.max(0,Math.round(k.getBoundingClientRect().bottom-e.getBoundingClientRect().top))+'px';
 $('askq').textContent=(st.station||'')+': are you ready?';
 if(c.round!==askedRound){askedRound=c.round;if(navigator.vibrate)navigator.vibrate([200,100,200])}}
$('asky').onclick=function(){if(st.check)send('QLC+CREW|place|'+st.check.round)};
/* What this station was asked to move by hand: each stays until its Done. Drawn again only when it changed, so a button under the finger stays. */
var movesDrawn='';
function drawMoves(){var m=st.moves||[],k=JSON.stringify(m);if(k===movesDrawn)return;movesDrawn=k;
 var d=$('moves');clear(d);
 m.forEach(function(x){var c=el('div');c.appendChild(el('b','',x.text));c.appendChild(el('span','','called in cue '+x.cue));
  var b=el('button','','Done');b.type='button';
  b.onclick=function(){send('QLC+CREW|done|'+x.fixture+'|'+x.serial);if(navigator.vibrate)navigator.vibrate(30)};
  c.appendChild(b);d.appendChild(c)})}
setInterval(label,250);
function draw(){
 var locked=!!st.locked,open=!locked&&!!st.known;
 $('scan').style.display=open?'none':'block';
 $('main').style.display=open?'flex':'none';
 $('who').textContent=open?st.station:'Crew';
 $('lock').className=locked?'show':'';
 $('scan').textContent=locked?'Give the crew PIN to see your calls.':
  badPair?'This QR is not valid for this show now. Ask the console for your station\u2019s QR again.':
  'Scan your station\u2019s QR code: the console shows one for each crew station (Settings \u25b8 Crew & Phones \u25b8 Edit\u2026).';
 if(!open){label();return}
 var c=st.call||'';$('call').className=c;$('word').textContent=c===''?'NO CALL':c;
 $('text').textContent=c===''?'Wait for your standby.':(st.text||'');
 $('cue').textContent=c===''?'':cueWords(st.cue);
 var l=$('up');clear(l);
 (st.upcoming||[]).forEach(function(u){var li=el('li');li.appendChild(el('span','n',u.standby||''));
  li.appendChild(el('span','c',cueWords(u)));l.appendChild(li)});
 drawMoves();
 $('uph').style.display=(st.upcoming||[]).length?'':'none';
 label()}
$('ack').onclick=function(){if(this.disabled||st.call!=='STANDBY'||!st.cue)return;send('QLC+CREW|ack|'+st.cue.id);if(navigator.vibrate)navigator.vibrate(30)};
$('pinok').onclick=function(){var p=$('pin').value;if(p){save('crewpin',p);send('QLC+CREW|pin|'+p)}};
function beat(){send('QLC+CREW|beat')}
/* The page says it is there from the start (250 ms, the console's beat): its link check needs the answers. */
beatTimer=setInterval(beat,250);
/* Too many tries, by anyone: the PIN kept here may well be right, so it is
   kept and tried again; only a wrong one is forgotten. */
var since=0,pinRetry=null;
function pinSaid(w){$('pinerr').textContent=w==='ok'?'':w==='locked'?'Too many tries: trying yours again in half a minute.':'Wrong crew PIN.';
 clearTimeout(pinRetry);
 if(w==='locked')pinRetry=setTimeout(function(){var p=load('crewpin');if(p)send('QLC+CREW|pin|'+p)},30000);
 else if(w!=='ok')save('crewpin',null)}
/* The Wi-Fi went without closing the socket: the browser may keep it for
   minutes, saying nothing. After three quiet seconds it is given up and a
   new one tried, with the page's own card and PIN. */
var GONE=3000;
function dropDead(){if(!ws)return;var t=performance.now()-Math.max(heard,since);
 if(ws.readyState===1?t<GONE:t<2*GONE)return;
 var w=ws,gone=w.onclose;w.onopen=w.onclose=w.onerror=w.onmessage=null;try{w.close()}catch(e){}
 if(gone)gone()}
setInterval(dropDead,500);
function connect(){
 since=performance.now();
 ws=new WebSocket((location.protocol==='https:'?'wss://':'ws://')+location.host+'/qlcplusWS');
 ws.onopen=function(){retry=500;send('QLC+CREW|hello');
  // Who this is first, then its PIN: a phone the console knows is not one more stranger guessing.
  var pr=load('crewpair');if(pr)send('QLC+CREW|pair|'+pr);
  var p=load('crewpin');if(p)send('QLC+CREW|pin|'+p)};
 ws.onclose=function(){ws=null;heard=-1;label();
  $('hint').textContent='Lost the console. Reconnecting…';setTimeout(connect,retry);retry=Math.min(retry*2,4000)};
 ws.onerror=function(){try{ws.close()}catch(e){}};
 ws.onmessage=function(e){var p=String(e.data).split('|');heard=performance.now();
  if(p[0]==='CREW'&&p[1]==='state'){try{st=JSON.parse(p.slice(2).join('|'))}catch(x){return}
   $('hint').textContent='';
   draw()}
  else if(p[0]==='CREW'&&p[1]==='pin')pinSaid(p[2]);
  else if(p[0]==='CREW'&&p[1]==='pairack'&&p[2]==='bad'){save('crewpair',null);badPair=true;draw()}
  else if(p[0]==='CREW'&&p[1]==='doneack'&&p[2]!=='ok'){$('hint').textContent=p[2]==='needpin'?'Give the PIN first.':'That move was called again: look at it once more.'}
  else if(p[0]==='CREW'&&p[1]==='ackack'&&p[2]!=='ok'){
   $('hint').textContent=p[2]==='needpin'?'Give the PIN first.':'That standby has moved on.'}};
}
connect();
})();
</script></body></html>
)HTML";

QString WebAccessCrew::html()
{
    return QString::fromUtf8(kPage);
}
