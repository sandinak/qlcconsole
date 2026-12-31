/*
  Q Light Controller Plus - qlcconsole
  webaccessspotterpage.cpp

  The spotter's phone page (board Q403 A): one self-contained document,
  served at /spotter. Phone first. Every name from the show goes in with
  textContent, never as HTML.

  The hold button: a touch (or mouse) down is HELD, its lift, cancel or a
  finger sliding off is LET GO. The page says it is still there every
  beat; hidden, closed, or with its socket gone it lets go at once and the
  console lets go too when the beats stop (the lease).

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

#include "webaccessspotter.h"

static const char kPage[] = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover, user-scalable=no">
<meta name="theme-color" content="#101214">
<title>qlcconsole Spotter</title>
<style>
:root{--bg:#101214;--card:#1b1f23;--fg:#eceff1;--dim:#8d99a3;--arm:#ffd600;--warn:#e0a21b;--stop:#c0392b;--line:#2b3238;--cut:#607d8b;--go2:#38c161}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent;-webkit-user-select:none;user-select:none;-webkit-touch-callout:none}
html,body{margin:0;background:var(--bg);color:var(--fg);font:18px/1.3 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif}
/* The page is exactly the screen left between the browser's bars (--h, kept by
   fit()): only the hazard list scrolls, so ARM, KILL and HOLD are always whole
   and in reach, on a short screen or a wide one (the owner's Duo, 2026-12-23). */
body{position:relative;display:flex;flex-direction:column;height:100vh;height:var(--h,100dvh);overflow:hidden;padding:env(safe-area-inset-top) 16px env(safe-area-inset-bottom)}
header{display:flex;align-items:center;gap:10px;padding:12px 0 6px}
#who{flex:1;min-width:0;font-size:17px;font-weight:700;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
#dot{width:12px;height:12px;border-radius:50%;background:var(--stop);flex:0 0 12px}
#dot.on{background:var(--fg)}
.chip{font-size:13px;font-weight:700;letter-spacing:.06em;padding:3px 9px;border-radius:99px;background:var(--line);color:var(--dim)}
.chip.live{background:#2e7d32;color:#fff}
#change{font:inherit;font-size:15px;color:var(--dim);background:none;border:0;text-decoration:underline;padding:4px}
#pick{display:none;flex-direction:column;gap:12px;padding-top:8px}
#pick p{margin:4px 0;color:var(--dim)}
#names{display:flex;flex-direction:column;gap:12px}
#pick button{font:inherit;font-size:22px;font-weight:700;color:var(--fg);background:var(--card);border:1px solid var(--line);border-radius:16px;min-height:64px;width:100%}
header,#call,#acts,#unlockslot,#hint,#stale,#nolink,.firing{flex:none}
#pick{overflow-y:auto}
#main{display:none;flex:1;min-height:0;flex-direction:column}
#call{border-radius:16px;padding:14px 16px;margin:4px 0 10px;background:var(--card);border:1px solid var(--line)}
#call b{display:block;font-size:46px;line-height:1.05;letter-spacing:.04em}
#say{font-size:18px;margin-top:4px;overflow-wrap:anywhere}
#call.STANDBY,#call.HOLD{background:#3a2c05;border-color:var(--warn)}#call.STANDBY b,#call.HOLD b{color:var(--warn)}
#call.READY{background:var(--arm);border-color:var(--arm);color:#101214}#call.READY b{color:#101214}
#call.GO,#call.ON{background:#5c1010;border-color:#ff5252}#call.GO b,#call.ON b{color:#fff}
#call.ARMED{background:var(--arm);border-color:var(--arm);color:#101214}#call.ARMED b{color:#101214}
#call.WAITING{border-color:var(--arm)}#call.WAITING b{color:var(--arm)}
#call.SAFE{border-color:#6fd08a}#call.SAFE b{color:#6fd08a}
#call.DRY{border:2px dashed var(--go2)}#call.DRY b{color:var(--go2)}
.firing{display:none;border-radius:12px;padding:10px 14px;margin:0 0 8px;font-weight:700}
@media(max-height:600px){.firing{font-size:15px;line-height:1.2;padding:5px 10px;margin:0 0 5px}}
#real.show{display:block;background:#c62828;color:#fff}#dry.show{display:block;border:2px dashed var(--go2);color:var(--go2)}
#call.REFUSED{background:#3d1212;border-color:var(--stop)}#call.REFUSED b{color:#ff8a80}
#call.CUT,#call.LOCKED{border-color:#90a4ae}#call.CUT b,#call.LOCKED b{color:#eceff1}
ul{list-style:none;margin:0 0 10px;padding:0;flex:1 1 0;min-height:0;overflow-y:auto}
li{background:var(--card);border:1px solid var(--line);border-radius:12px;padding:8px 12px;margin-bottom:6px}
li .n{font-weight:700}
li .s{float:right;font-size:14px;font-weight:700;letter-spacing:.06em;color:var(--dim)}
li .c{display:block;font-size:15px;color:var(--dim)}
li .w{display:block;font-size:15px;color:var(--warn)}
#acts{display:flex;gap:10px;margin-bottom:10px}
#acts button{flex:1;font:inherit;font-size:20px;font-weight:800;letter-spacing:.06em;min-height:56px;border-radius:16px;border:3px solid var(--line);background:var(--card);color:var(--fg)}
#arm{display:none}
#arm.on{background:var(--arm);border-color:var(--arm);color:#101214}
#kill{border-color:var(--stop)!important;color:#ff8a80!important}
#acts button:disabled{opacity:.4}
#hold{flex:0 1 auto;margin-top:auto;margin-bottom:14px;height:calc(var(--h,100vh)*.32);min-height:76px;width:100%;border-radius:24px;border:4px solid #b0bec5;background:#2a333b;color:#fff;font:inherit;font-size:40px;font-weight:800;letter-spacing:.06em;touch-action:none}
#hold.standby{border-color:var(--warn);color:var(--warn)}
#hold.ready{border-color:var(--arm)}
#hold.down{background:var(--arm);border-color:var(--arm);color:#101214}
#hold.late{border-color:var(--warn);color:var(--warn)}
#hold:disabled{background:var(--card);border-style:dashed;border-color:var(--line);color:var(--dim);font-size:30px}
#nolink{display:none;text-align:center;font-size:24px;font-weight:800;letter-spacing:.06em;color:#fff;background:var(--stop);border-radius:12px;padding:12px 8px;margin:4px 0 8px}
#nolink.show{display:block}
#change:disabled{opacity:.3}
#stale{display:none;font-size:15px;font-weight:700;letter-spacing:.08em;color:var(--dim);padding:0 0 4px}
#main.stale #stale{display:block}
#main.stale #call,#main.stale #hz{opacity:.35;filter:grayscale(1)}
#hint{text-align:center;font-size:15px;color:var(--warn);min-height:1.3em;padding-bottom:6px}
#lock{position:fixed;inset:0;background:rgba(10,12,14,.96);display:none;flex-direction:column;justify-content:center;gap:14px;padding:24px}
#lock.show{display:flex}
#lock input{font:inherit;font-size:32px;text-align:center;letter-spacing:.3em;padding:14px;border-radius:14px;border:1px solid var(--line);background:var(--card);color:var(--fg);width:100%;-webkit-user-select:text;user-select:text}
#lock p{margin:0;text-align:center;color:var(--dim)}
#lock .err{color:var(--warn);min-height:1.3em}
#pinok{font:inherit;font-weight:700;min-height:64px;border-radius:16px;border:1px solid var(--line);background:var(--card);color:var(--fg)}
/* Board Q443 A: a paired phone's KILL works before its PIN, so the PIN is asked in the page, not over it. */
#lock.inline{position:static;display:grid;grid-template-columns:1fr auto;gap:8px;padding:10px 12px;margin-bottom:10px;background:var(--card);border:1px solid var(--warn);border-radius:16px}
#lock.inline p{grid-column:1/-1;text-align:left;color:var(--fg);font-size:16px}
#lock.inline .err{grid-column:1/-1;grid-row:3;min-height:0}
#lock.inline input{grid-column:1;grid-row:2;font-size:22px;padding:6px 8px;letter-spacing:.2em}
#lock.inline #pinok{grid-column:2;grid-row:2;min-height:48px;padding:0 18px}
/* A laser's or haze's spotter has no HOLD: ARM and KILL take its place. */
#main.nohold #hold{display:none}
#main.nohold #acts button{min-height:max(76px,calc(var(--h,100vh)*.18))}
@media (min-width:700px){body{max-width:640px;margin:0 auto}}
@media (max-height:620px){#call{padding:8px 12px}#call b{font-size:32px}#say{font-size:16px}#hold{margin-bottom:8px;font-size:32px}header{padding:6px 0 2px}}
/* Short and wide (a phone on its side): what is happening on the left, the buttons on the right. */
@media (max-height:480px) and (min-width:480px){body{max-width:none}
#main[style*="flex"]{display:grid!important;column-gap:12px;grid-template-columns:1fr 1fr;grid-template-rows:auto auto auto minmax(0,1fr)}
#stale{grid-column:1;grid-row:1}#call{grid-column:1;grid-row:2}#unlockslot{grid-column:1;grid-row:3}#hz{grid-column:1;grid-row:4}
#acts{grid-column:2;grid-row:1/3;margin-top:4px}#hint{grid-column:2;grid-row:3}#hold{grid-column:2;grid-row:4;height:auto;margin-top:0}
#main.nohold #acts{grid-row:1/5}}
/* ARMED and READY are yellow, as on the console; green would read as SAFE. */
/* The ready check: laid over the page, so nothing under it moves (a finger may be on its way to ARM or KILL).
   Blue: no state of a cue or a hazard is. ask() places it. */
#ask{position:absolute;z-index:1;display:none;flex-direction:column;justify-content:center;gap:8px;padding:10px 14px 12px;border-radius:16px;background:#12304f;border:2px solid #7ab8ff}
#ask.show{display:flex}
#askq{font-size:21px;font-weight:800;line-height:1.15;overflow-wrap:anywhere}
#asky{font:inherit;font-size:24px;font-weight:800;min-height:64px;border-radius:14px;border:0;background:#7ab8ff;color:#06182b}
#in{display:none;font-size:14px;line-height:1.2;font-weight:700;padding:3px 9px;border-radius:99px;background:#12304f;color:#cfe5ff;white-space:nowrap}
</style></head><body>
<div id="ask"><div id="askq"></div><button id="asky" type="button">Yes, I’m in place</button></div>
<div id="nolink">NO LINK — NOT HOLDING</div>
<header><span id="dot"></span><span id="who">Connecting&hellip;</span><button id="change" type="button">Change</button><span id="in">✓ In place</span><span class="chip" id="mode">&nbsp;</span></header>
<div id="pick"><p id="which">Which spotter are you? Each hazard fires only while its own spotter holds.</p><p id="scan" style="display:none"></p><div id="names"></div></div>
<div id="main">
<div id="stale">LAST KNOWN (NO LINK)</div>
<div id="real" class="firing"></div><div id="dry" class="firing"></div>
<div id="call"><b id="word">NO CALL</b><div id="say"></div></div>
<ul id="hz"></ul>
<div id="acts"><button id="arm" type="button">ARM</button><button id="kill" type="button">KILL</button></div>
<div id="unlockslot"></div>
<div id="hint"></div>
<button id="hold" type="button" disabled>HOLD</button>
</div>
<div id="lock"><p id="lockmsg">Type your PIN before this phone can hold a hazard. It is on your sheet, or ask the board operator.</p>
<input id="pin" type="password" inputmode="numeric" pattern="[0-9]*" maxlength="8" autocomplete="off" placeholder="PIN">
<div class="err" id="pinerr"></div><button id="pinok" type="button">Unlock</button></div>
<script>
(function(){
var $=function(i){return document.getElementById(i)};
var badPair=false,ws=null,st={},retry=500,down=false,beatTimer=null,wake=null,heard=-1,since=0,pinRetry=null,wasReal='';
/* No word from the console for this long (its beats are answered): no link. */
var QUIET=1500;
function load(k){try{return sessionStorage.getItem(k)}catch(e){return null}}
function save(k,v){try{if(v===null)sessionStorage.removeItem(k);else sessionStorage.setItem(k,v)}catch(e){}}
/* The QR opens /spotter?w=<show>&s=<id>&t=<token>: kept for this tab, off the address bar. */
(function(){try{var q=new URLSearchParams(location.search),w=q.get('w'),i=q.get('s'),t=q.get('t');
 if(w&&i&&t){save('pair',w+'|'+i+'|'+t);history.replaceState(null,'',location.pathname)}}catch(e){}})();
function send(t){if(ws&&ws.readyState===1)ws.send(t)}
function clear(e){while(e.firstChild)e.removeChild(e.firstChild)}
function el(tag,cls,text){var e=document.createElement(tag);if(cls)e.className=cls;if(text!==undefined)e.textContent=text;return e}
/* How tall the page may be, whatever bars the browser shows now. */
function fit(){if(document.documentElement&&document.documentElement.style)document.documentElement.style.setProperty('--h',window.innerHeight+'px')}
fit();window.addEventListener('resize',fit);window.addEventListener('orientationchange',fit);
function linked(){return !!ws&&ws.readyState===1&&heard>=0&&performance.now()-heard<QUIET}
/* Nothing is called of this spotter now. */
function idle(){var c=st.call||'';return c===''||c==='SAFE'}
/* The button says, in words, what a touch does now. */
function label(){var h=$('hold'),ok=linked();
 $('nolink').className=ok?'':'show';$('dot').className=ok?'on':'';
 /* With no link the call and the cues are only what was last heard: dimmed
    and said so, and the mode is what it was, not what the console sees. */
 $('main').className=(ok?'':'stale')+(st.holds===false?' nohold':'');
 $('mode').textContent=ok?(st.mode||''):(st.mode?'WAS '+st.mode:'');$('mode').className=ok&&st.mode==='LIVE'?'chip live':'chip';ask(ok);
 var off=!ok?'NO LINK':st.elsewhere?'HELD ELSEWHERE':st.nopin?'NO PIN SET':st.pin?'LOCKED':'';
 h.disabled=off!=='';
 if(off!==''){if(down)lift();h.className='';h.textContent=off}
 /* Held with nothing called (too late for the cue that went, or it is over): it counts for nothing, and
    down at the next call it is refused. A big yellow HOLDING said it was working. */
 else if(down&&idle()){h.className='late';h.textContent='LET GO'}
 else if(down){h.className='down';h.textContent='HOLDING'}
 else{h.className=st.call==='STANDBY'||st.call==='HOLD'||st.call==='REFUSED'?'standby':st.call==='READY'?'ready':'';h.textContent='HOLD'}
 $('change').disabled=down||st.call==='GO'||st.call==='ON';
 /* ARM (a Running hazard on their list) and KILL: words, never colour alone. */
 var a=$('arm');a.style.display=st.arms?'block':'none';
 /* Locked, ARM waits for the PIN; a DISARM never does (it only makes it safer). */
 a.disabled=!ok||!!st.armElsewhere||(!!st.pin&&!st.armed);
 a.className=st.armed?'on':'';a.textContent=!ok?'ARM — NO LINK':st.armElsewhere?'ARMED ELSEWHERE':st.armed?'ARMED — TAP TO DISARM':st.nopin?'ARM — NO PIN SET':st.pin?'ARM — LOCKED':'ARM';
 /* KILL as the console says (board Q443 A: a paired phone's needs no PIN). */
 $('kill').disabled=!ok||!killOk()}
/* Whether KILL works now, as the console says (a console before Q443 A sends no "kill": the PIN then). */
function killOk(){return st.kill===undefined?!st.pin:!!st.kill}
/* The hold: down only by a touch on the button, up by anything else. */
function press(){if(down||$('hold').disabled)return;down=true;send('QLC+SPOT|hold|1');beat();label();
 if(navigator.vibrate)navigator.vibrate(30);
 if(navigator.wakeLock&&!wake)navigator.wakeLock.request('screen').then(function(w){wake=w},function(){})}
function lift(){if(!down)return;down=false;send('QLC+SPOT|hold|0');beat();label()}
function beat(){send('QLC+SPOT|beat|'+(down?1:0))}
var h=$('hold');
['pointerdown','touchstart','mousedown'].forEach(function(t){h.addEventListener(t,function(e){if(e&&e.preventDefault)e.preventDefault();press()})});
['pointerup','pointercancel','pointerleave','touchend','touchcancel','mouseup','mouseleave','lostpointercapture'].forEach(function(t){h.addEventListener(t,function(e){if(e&&e.preventDefault)e.preventDefault();lift()})});
h.addEventListener('contextmenu',function(e){if(e&&e.preventDefault)e.preventDefault()});
/* Hidden, closed, asleep: let go now, the console too. */
document.addEventListener('visibilitychange',function(){if(document.hidden)lift()});
window.addEventListener('pagehide',function(){lift()});
window.addEventListener('blur',function(){lift()});
/* The ready check (the Run tab's Ready Check): asked until answered, never while there is something to hold or
   do. SAFE is what a laser's spotter reads with nothing to do. ARMED, WAITING and LOCKED OUT stay in view, and so
   do FIRES FOR REAL and DRY RUN: the question then lies over the list of hazards. It ends above ARM, always. */
var askedRound=-1;
function ask(ok){var c=st.check,w=st.call||'',calm=w===''||w==='SAFE',still=calm||w==='ARMED'||w==='WAITING'||w==='LOCKED OUT';
 var a=!!c&&!c.in&&ok&&!st.locked&&!!st.known&&still&&!down,e=$('ask');
 $('in').style.display=c&&c.in&&ok?'inline':'none';
 if(a)$('askq').textContent=(st.spotter||'')+': are you ready?';
 e.className=a?'show':'';
 if(!a)return;
 var top=calm&&!st.real&&!st.dry,k=$(top?'call':'hz');
 if(k.getBoundingClientRect){var r=k.getBoundingClientRect(),y=document.body.getBoundingClientRect().top;
  e.style.left=(r.left-4)+'px';e.style.width=(r.width+8)+'px';e.style.minHeight=Math.max(0,Math.round(r.bottom-(top?y+6:r.top)))+'px';
  e.style.top=Math.max(0,Math.round(r.bottom-y-e.getBoundingClientRect().height))+'px'}
 if(c.round!==askedRound){askedRound=c.round;if(navigator.vibrate)navigator.vibrate([200,100,200])}}
$('asky').onclick=function(){if(st.check)send('QLC+SPOT|place|'+st.check.round)};
setInterval(label,250);
function draw(){
 var picking=!st.known;
 $('pick').style.display=picking?'flex':'none';
 $('main').style.display=picking?'none':'flex';
 $('change').style.display=picking||st.paired?'none':'';
 $('who').textContent=picking?'Spotter':st.spotter;
 $('mode').textContent=st.mode||'';$('mode').className=st.mode==='LIVE'?'chip live':'chip';
 /* Locked: the PIN over the page -- or, when KILL works already (a paired
    phone, board Q443 A), in the page above HOLD, KILL left in reach. */
 var lk=$('lock'),inl=!picking&&!!st.pin&&!st.nopin&&killOk();
 if(inl&&lk.parentNode!==$('unlockslot'))$('unlockslot').appendChild(lk);
 else if(!inl&&lk.parentNode!==document.body)document.body.appendChild(lk);
 $('lockmsg').textContent=inl?'KILL works now. Type your PIN to hold or arm.':'Type your PIN before this phone can hold a hazard. It is on your sheet, or ask the board operator.';
 lk.className=st.pin&&!st.nopin?(inl?'inline':'show'):'';
 if(picking){var n=$('names');clear(n);
  $('scan').style.display=st.phones?'':'none';$('which').style.display=st.phones?'none':'';
  $('scan').textContent=st.nopin?'This show has no PIN, so no phone can hold. The console must set one (Settings \u25b8 Operate & PIN).':badPair?'This QR is not valid for this show now. Ask the console for your QR again.':'Scan your QR code to pair this phone: the console shows one for each spotter (Settings \u25b8 Hazards).';
  (st.spotters||[]).forEach(function(s){var b=el('button','',s);b.onclick=function(){save('spotter',s);send('QLC+SPOT|pick|'+s)};n.appendChild(b)});
  /* With the phones on the console keeps the names back, so none here says nothing about the show. */
  if(!st.phones&&!(st.spotters||[]).length)n.appendChild(el('p','','No spotters in this show yet: the console names them and gives each hazard its spotters (Settings \u25b8 Hazards \u25b8 Edit\u2026).'));
  label();return}
 var c=st.call||'';$('call').className=c;$('word').textContent=c===''?'NO CALL':c==='GO'||c==='ON'?'ACTIVE':c==='HOLD'?'PRESS HOLD':c;$('say').textContent=st.say||'';
 /* Dry or Live: steady, for as long as it is so. */
 if(st.real&&st.real!==wasReal&&navigator.vibrate)navigator.vibrate([200,100,200]);
 wasReal=st.real||'';
 ['real','dry'].forEach(function(i){var t=st[i]||'';$(i).textContent=t;$(i).className=t?'firing show':'firing'});
 var l=$('hz');clear(l);
 (st.hazards||[]).forEach(function(z){var li=el('li');li.appendChild(el('span','s',z.state==='ON'||z.state==='GO'?'ACTIVE':z.state||'idle'));li.appendChild(el('span','n',z.name));
  var cues=(z.cues||[]).map(function(q){return (q.num?q.num+' ':'')+q.name}).join(' · ');
  li.appendChild(el('span','c',(z.kind==='Running'?(z.hold?'Running (arm and hold) · ':'Running (arm) · '):'')+(cues?'Next: '+cues:'No cue to come fires it')));
  if((z.with||[]).length)li.appendChild(el('span','w','Also needs: '+z.with.join(', ')));
  l.appendChild(li)});
 var hint='';
 if(st.nopin)hint='This show has no PIN, so no phone can hold or arm. The console must set one (Settings \u25b8 Operate & PIN).'+(killOk()?' KILL works.':'');
 else if(st.elsewhere)hint='Held on another phone: only that phone can hold this spotter.';
 else if(st.release)hint='Let go: lift your finger, then press again.';
 else if(down&&!st.held)hint='Not held: the console did not take it.';
 else if(down&&idle())hint='Nothing is called now. Let go, and press again at the next call.';
 $('hint').textContent=hint;
 /* The console let go (a lapse, a kill, a disarm): the page lets go too,
    and only a new touch holds again. */
 if(down&&!st.held&&st.release)lift();
 label();
}
/* Changing who you are is refused while holding or firing. */
$('change').onclick=function(){if(down||st.call==='GO'||st.call==='ON')return;save('spotter',null);send('QLC+SPOT|pick|')};
/* ARM toggles; DISARM always goes. KILL: every hazard off at once. */
$('arm').onclick=function(){if(this.disabled)return;send('QLC+SPOT|arm|'+(st.armed?0:1+(st.seen===undefined?'':'|'+st.seen)))};
$('kill').onclick=function(){if(this.disabled)return;send('QLC+SPOT|kill');if(navigator.vibrate)navigator.vibrate(60);
 $('hint').textContent='KILL sent: every hazard off and disarmed.'};
$('pinok').onclick=function(){var p=$('pin').value;if(p){save('pin',p);send('QLC+SPOT|pin|'+p)}};
/* Too many tries, by anyone: the PIN kept here may well be right, so it is
   kept and tried again; only a wrong one is forgotten. */
function pinSaid(w){$('pinerr').textContent=w==='ok'?'':w==='locked'?'Too many tries: trying yours again in half a minute.':'Wrong PIN.';
 clearTimeout(pinRetry);
 if(w==='locked')pinRetry=setTimeout(function(){var p=load('pin');if(p)send('QLC+SPOT|pin|'+p)},30000);
 else if(w!=='ok')save('pin',null)}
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
 ws.onopen=function(){retry=500;$('dot').className='on';send('QLC+SPOT|hello');
  /* Who this is first, then its PIN: a phone the console knows is not one more stranger guessing. */
  var pr=load('pair');if(pr)send('QLC+SPOT|pair|'+pr);
  else{var s=load('spotter');if(s)send('QLC+SPOT|pick|'+s)}
  var p=load('pin');if(p)send('QLC+SPOT|pin|'+p)};
 ws.onclose=function(){$('dot').className='';ws=null;heard=-1;
  /* No socket: the console lets go when the beats stop; the page says so. */
  lift();label();
  $('hint').textContent='Lost the console: not holding. Reconnecting…';setTimeout(connect,retry);retry=Math.min(retry*2,4000)};
 ws.onerror=function(){try{ws.close()}catch(e){}};
 ws.onmessage=function(e){var p=String(e.data).split('|');heard=performance.now();
  if(p[0]==='SPOT'&&p[1]==='state'){try{st=JSON.parse(p.slice(2).join('|'))}catch(x){return}
   if(st.beat&&!beatTimer)beatTimer=setInterval(beat,st.beat);draw()}
  else if(p[0]==='RUN'&&p[1]==='pin')pinSaid(p[2]);
  else if(p[0]==='SPOT'&&p[1]==='ack'&&p[2]!=='ok'){
   if(p[2]==='elsewhere')$('hint').textContent='Held on another phone.';
   else if(p[2]==='release')$('hint').textContent='Let go: lift your finger, then press again.';
   else if(p[2]==='needpin'&&$('lock').className!=='inline')$('lock').className='show';
   lift()}
  else if(p[0]==='SPOT'&&p[1]==='pairack'){
   if(p[2]==='bad'){save('pair',null);badPair=true;var s2=load('spotter');if(s2)send('QLC+SPOT|pick|'+s2);draw()}
   else if(p[2]==='wait'){$('hint').textContent='The console is opening its show…';setTimeout(function(){var pr=load('pair');if(pr)send('QLC+SPOT|pair|'+pr)},1000)}
   else if(p[2]==='release')$('hint').textContent='Let go first, then scan the other QR.'}
  else if(p[0]==='SPOT'&&(p[1]==='armack'||p[1]==='killack')&&p[2]!=='ok'){
   if(p[2]==='needpin'){if($('lock').className!=='inline')$('lock').className='show'}
   else if(p[2]==='elsewhere')$('hint').textContent='Armed on another phone.';
   else if(p[2]==='noarm')$('hint').textContent='No Running hazard is on your list.'
   else if(p[2]==='release')$('hint').textContent='The show changed as you tapped: tap ARM again.'}};
}
connect();
})();
</script></body></html>
)HTML";

QString WebAccessSpotter::html()
{
    return QString::fromUtf8(kPage);
}
