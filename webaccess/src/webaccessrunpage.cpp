/*
  Q Light Controller Plus - qlcconsole
  webaccessrunpage.cpp

  The phone / tablet Run page: one self-contained document, served at /run.
  Everything the show says (names, numbers) goes in with textContent, never
  as HTML.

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

#include "webaccessrun.h"
#include "webaccessgamepad.h"

/* Split in literals: a compiler limit on one string's length. */
static const char kHead[] = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<meta name="theme-color" content="#101214">
<title>qlcconsole Run</title>
<style>
:root{--bg:#101214;--card:#1b1f23;--fg:#eceff1;--dim:#8d99a3;--go:#2e9e4f;--go2:#38c161;--warn:#e0a21b;--stop:#c0392b;--line:#2b3238}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
html,body{margin:0;height:100%;background:var(--bg);color:var(--fg);font:18px/1.3 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;touch-action:manipulation}
body{display:flex;flex-direction:column;min-height:100dvh;padding:env(safe-area-inset-top) 16px env(safe-area-inset-bottom)}
header{display:flex;align-items:center;gap:10px;padding:12px 0 6px}
#where{flex:1;min-width:0;font-size:16px;color:var(--dim);white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.chip{font-size:13px;font-weight:700;letter-spacing:.06em;padding:3px 9px;border-radius:99px;background:var(--line);color:var(--dim)}
.chip.live{background:#c62828;color:#fff}
.chip.blue{background:#1565c0;color:#fff}
#teach,#blindchip{display:none}
#held{font-size:14px;color:#64b5f6;padding:0 0 6px}
#held:empty{display:none}
#rigrow{display:none}
#rigrow button{min-height:52px;width:auto;min-width:0;flex:1.2}
#rigrow #soloprev,#rigrow #solonext{flex:0 0 56px}
#rigrow #solo{flex:2.4;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
#blind.on{background:#1565c0;border-color:#42a5f5;color:#fff}
#solo.on{background:var(--warn);border-color:var(--warn);color:#101214}
#dot{width:12px;height:12px;border-radius:50%;background:var(--stop)}
#dot.on{background:var(--go2)}
#section{font-size:15px;color:var(--warn);min-height:1.3em;padding:2px 0 8px;text-transform:uppercase;letter-spacing:.08em}
.card{background:var(--card);border:1px solid var(--line);border-radius:16px;padding:14px 16px;margin-bottom:10px}
.card small{display:block;font-size:12px;letter-spacing:.12em;text-transform:uppercase;color:var(--dim);margin-bottom:2px}
.num{font-size:44px;font-weight:800;line-height:1.05;font-variant-numeric:tabular-nums}
.name{font-size:22px;overflow-wrap:anywhere}
#next .num{font-size:30px;color:var(--go2)}
#next .name{font-size:19px}
#sub{color:var(--warn);font-size:17px;min-height:1.3em;margin:-2px 0 6px}
#sub:empty{display:none}
#nmach{font-size:15px;opacity:.85;margin-top:4px}
#xmoves{color:var(--warn);font-size:17px;margin-top:4px}
#nmach:empty,#xmoves:empty{display:none}
main{flex:1;display:flex;flex-direction:column;justify-content:flex-start}
#pad{margin-top:auto;padding:8px 0 14px}
button{font:inherit;color:var(--fg);border:0;border-radius:18px;background:var(--card);border:1px solid var(--line);min-height:64px;width:100%;font-weight:700;letter-spacing:.04em}
button:active{filter:brightness(1.4)}
button:disabled{opacity:.35}
#go{min-height:30vh;min-height:30dvh;font-size:56px;background:var(--go);border-color:var(--go2);color:#fff;margin-bottom:10px}
#go:active{background:var(--go2)}
.row{display:flex;gap:10px;margin-bottom:10px}
#stop.armed,#lockstop.armed{background:var(--stop);border-color:#e57368;color:#fff}
.notes div{font-size:15px;padding:2px 0;color:var(--dim)}
.notes b{color:var(--fg)}
.notes .done{text-decoration:line-through}
#subrow{display:none}
#masters{display:none}
.mrow{display:flex;align-items:center;gap:10px;margin:6px 0}
.mrow span{width:34%;font-size:16px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.mrow output{width:3.2em;text-align:right;font-variant-numeric:tabular-nums;color:var(--dim)}
.mrow input{flex:1;min-width:0;height:36px}
#hold.paused{background:var(--warn);border-color:var(--warn);color:#101214}
#msg{min-height:1.4em;text-align:center;font-size:15px;color:var(--warn);padding-bottom:6px}
#lock{position:fixed;inset:0;background:rgba(10,12,14,.96);display:none;flex-direction:column;justify-content:center;gap:14px;padding:24px}
#lock.show{display:flex}
#lock input{font:inherit;font-size:32px;text-align:center;letter-spacing:.3em;padding:14px;border-radius:14px;border:1px solid var(--line);background:var(--card);color:var(--fg);width:100%}
#lock p{margin:0;text-align:center;color:var(--dim)}
#lock .err{color:var(--warn);min-height:1.3em}
#status{display:none}
#status div{font-size:15px;padding:2px 0}
#status div.error{color:#ff8a80}
#status div.warning{color:var(--warn)}
#focuslink{display:none;color:var(--go2);font-weight:700;text-decoration:none}
#armed{display:none;text-align:center;font-size:14px;font-weight:700;letter-spacing:.1em;color:#101214;background:var(--warn);border-radius:8px;padding:3px;margin-bottom:8px}
#armed.stopped{background:var(--stop);color:#fff}
#armed.refused{background:transparent;color:var(--warn);border:2px solid var(--warn)}
#padhit{display:none;text-align:center;font-size:16px;font-weight:700;color:var(--warn);margin:-4px 0 8px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
#testbtn{width:auto;min-height:32px;font-size:14px;font-weight:400;padding:0 10px;margin:0 auto 10px;display:block;background:none;border:0;color:var(--dim);text-decoration:underline}
#statusline{display:none;flex-shrink:0;font-size:14px;color:var(--warn);padding:0 0 6px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
#statusline.error{color:#ff8a80}
#walk{display:none}
#noterow{margin:6px 0 0}
#note{flex:1;min-width:0;font:inherit;font-size:17px;padding:10px 12px;border-radius:12px;border:1px solid var(--line);background:var(--bg);color:var(--fg)}
#notesend{width:auto;flex:0 0 auto;min-width:5.5em;min-height:52px}
#notehint{font-size:14px;color:var(--warn)}
#notehint:empty{display:none}
@media (min-width:700px){body{max-width:640px;margin:0 auto}}
@media (min-width:1000px) and (orientation:landscape){
 body{max-width:1600px;margin:0 auto;display:grid;grid-template-columns:1.2fr 1fr;grid-template-rows:auto auto auto 1fr;column-gap:20px}
 header,#section,#held{grid-column:1 / span 2}
 #held:empty{display:block;padding:0}
 main{grid-column:1;grid-row:4;overflow:auto}
 #pad{grid-column:2;grid-row:4;margin-top:0;display:flex;flex-direction:column;justify-content:flex-end}
 #go{min-height:40dvh}
 #testbtn{margin:0 0 0 auto}
 #statusline{display:none !important}
}
@media (max-width:999px),(orientation:portrait){#status{display:none !important}}
</style></head><body>
<header><span id="dot"></span><span id="where">Connecting&hellip;</span><a id="focuslink" href="focus">Focus &rsaquo;</a><span class="chip blue" id="blindchip">BLIND</span><span class="chip blue" id="teach">TEACHING</span><span class="chip" id="mode">&nbsp;</span></header>
<div id="section"></div>
<div id="held"></div>
<div id="statusline"></div>
<main>
<div class="card" id="walk"><small id="walkcue">Walking</small><div class="row" id="noterow"><input id="note" type="text" maxlength="500" autocomplete="off" enterkeyhint="send" placeholder="Note on this cue: type, or the keyboard's mic"><button id="notesend" disabled>NOTE</button></div><div id="notehint"></div></div>
<div class="card" id="now"><small>On now</small><div class="num" id="nnum">&mdash;</div><div class="name" id="nname"></div><div id="nmach"></div><div id="nnotes"></div></div>
<div id="sub"></div>
<div class="card" id="next"><small>Next</small><div class="num" id="xnum">&mdash;</div><div class="name" id="xname"></div><div id="xmoves"></div><div id="xnotes"></div></div>
<div class="card" id="status"><small>Show status</small><div id="slist"></div></div>
<div class="card" id="masters"><small>Masters</small><div id="mlist"></div></div>
</main>
<div id="pad">
<div id="msg"></div>
<div id="armed">ARMED: LT + A IS GO</div>
<div id="padhit"></div>
<button id="go" disabled>GO</button>
<div class="row" id="subrow"><button id="subback" disabled>SUB BACK</button><button id="subgo" disabled>SUB GO</button></div>
<div class="row"><button id="back" disabled>BACK</button><button id="hold" disabled>HOLD</button><button id="stop" disabled>STOP</button></div>
<div class="row" id="rigrow"><button id="blind" disabled title="Blind: the rig muted, the console's screens live (Design)">BLIND</button><button id="soloprev" disabled title="Solo the previous layer">&lsaquo;</button><button id="solo" disabled title="Solo: only one layer of the cue in the Show Tree preview plays">SOLO</button><button id="solonext" disabled title="Solo the next layer">&rsaquo;</button></div>
<button id="testbtn" type="button">Controller test</button>
</div>
<div id="lock"><p id="lockwhy">This show asks for its PIN before the page can send GO. STOP and the pad's emergency stop work without it.</p>
<input id="pin" type="password" inputmode="numeric" pattern="[0-9]*" maxlength="8" autocomplete="off" placeholder="PIN">
<div class="err" id="pinerr"></div><button id="pinok">Unlock</button><button id="lockstop" disabled>STOP</button></div>
)HTML";

/* A note from the walk (board Q192): while the console's pad walks the
   show (st.walk), a note on the cue it walks -- typed, or said into the
   phone keyboard's microphone. The console keeps it as an open note on the
   cue and says so on the pad. Its own literal and script: kScript calls
   QWalk.paint() and QWalk.ack(). */
static const char kWalkScript[] = R"HTML(<script>
window.QWalk=(function(){
var $=function(i){return document.getElementById(i)},send=null,busy=null,ok=false,walk=null;
function say(t){$('msg').textContent=t||''}
/* A note needs the show's PIN, set and given here; never GO from the phone. */
function paint(st,unlocked,sendFn){
  send=sendFn;walk=st.walk||null;ok=!!st.pin&&!!unlocked;
  $('walk').style.display=walk?'block':'none';
  if(!walk)return;
  $('walkcue').textContent='Walking cue '+(walk.num||'')+(walk.name?' '+walk.name:'');
  $('notehint').textContent=!st.pin?'Set a show PIN (Settings \u25b8 Operate & PIN) to send notes.'
    :!unlocked?'Enter the show\'s PIN to send notes.':'';
  $('note').disabled=!ok;$('notesend').disabled=!ok||busy!==null}
function post(){
  var t=String($('note').value||'').trim();
  if(!t||!send||!walk||$('notesend').disabled)return;
  $('notesend').disabled=true;
  busy=setTimeout(function(){busy=null;$('notesend').disabled=!ok;
    say('Note not confirmed: the console did not answer.')},3000);
  /* The cue this page showed: the walk may follow a GO before it lands. */
  send('QLC+RUN|note|'+walk.id+'|'+t)}
function ack(a){
  if(busy!==null){clearTimeout(busy);busy=null}
  $('notesend').disabled=!ok;
  if(a==='ok'){$('note').value='';say('Note kept on the cue.');if(navigator.vibrate)navigator.vibrate(30)}
  else if(a==='moved')say('The walk moved to cue '+(walk&&walk.num?walk.num:'')+': note not kept.');
  else if(a==='nothing')say('Note not kept: the controller is not walking the show.');
  else if(a==='nopin')say('Note not kept: set a show PIN to send notes.');
  else if(a==='toosoon')say('Note not kept: one note a second. Send it again.');
  else if(a==='needpin')say('Note not kept: enter the PIN, then send it again.')}
$('notesend').onclick=post;
$('note').onkeydown=function(e){if(e.key==='Enter')post()};
return {paint:paint,ack:ack}})();
</script>
)HTML";

static const char kScript[] = R"HTML(<script>
(function(){
var $=function(i){return document.getElementById(i)};
var ws=null,st={},unlocked=false,retry=500,armedTimer=null,wake=null,lastHeld='';
function store(k,v){try{if(v===null)sessionStorage.removeItem(k);else sessionStorage.setItem(k,v)}catch(e){}}
function load(k){try{return sessionStorage.getItem(k)}catch(e){return null}}
function msg(t){$('msg').textContent=t||''}
function cue(n,o,sub){
  var x=o||{},num=x.num||'—',name=x.name||'';
  if(sub&&sub.num){name=(name?name+' · ':'')+sub.num+(sub.name?' '+sub.name:'')}
  $(n+'num').textContent=num;$(n+'name').textContent=name;
  var h=$(n+'notes');h.className='notes';h.textContent='';
  (x.notes||[]).forEach(function(e){var d=document.createElement('div'),b=document.createElement('b');
    b.textContent=e.kind+': ';d.appendChild(b);d.appendChild(document.createTextNode(e.text));
    if(e.done)d.className='done';h.appendChild(d)})}
/* The console's clock, asked for twice a second: a GO says when it was
   pressed by it, and is not played once it is old (a stalled Wi-Fi delivers
   what was sent seconds ago, all at once). Quiet for two seconds: no link. */
var stamp=null,heard=-1,wasLinked=true,seen=false;
function linked(){return !!ws&&ws.readyState===1&&(stamp===null||performance.now()-heard<2000)}
function lost(){return seen&&!linked()}
function canSend(){return !lost()&&st.remote&&st.hasList&&(unlocked||!st.pin)}
/* STOP needs no PIN (board Q323): a locked page can always stop the list. */
function canStop(){return st.remote&&st.hasList&&(unlocked||!st.pin||st.listStopNeedsPin===false)}
/* Blind and Solo need no cue list: the remote's rules alone. */
function canRig(){return !lost()&&st.remote&&(unlocked||!st.pin)}
function paint(){
  $('where').textContent=st.hasList?((st.production?st.production+' · ':'')+st.list):(st.remote===undefined?'Connecting…':'No main cue list');
  var m=$('mode');m.textContent=st.mode||'';m.className='chip'+(st.mode==='LIVE'?' live':'');
  $('section').textContent=st.section||'';
  cue('n',st.now,st.now&&st.now.sub);
  if(!st.running)$('nnum').textContent='Stopped';
  cue('x',st.next);
  $('nmach').textContent=st.machines||'';
  $('xmoves').textContent=[st.goMoves,st.backMoves].filter(Boolean).join(' · ');
  if(st.hasList&&!st.next)$('xnum').textContent='End of the list';
  var s=st.subNext;$('sub').textContent=s?'Sub next: '+s.num+(s.name?' '+s.name:''):'';
  $('subrow').style.display=st.hasSub?'flex':'none';
  var ok=canSend();
  ['go','back','subgo','subback'].forEach(function(i){$(i).disabled=!ok});
  $('stop').disabled=$('lockstop').disabled=!canStop();
  $('hold').disabled=!ok||!st.running;
  $('hold').textContent=st.paused?'RESUME':'HOLD';
  $('hold').className=st.paused?'paused':'';
  masters(ok);
  $('dot').className=ws&&ws.readyState===1&&!lost()?'on':'';
  if(lost())msg(NOLINK);else if($('msg').textContent===NOLINK)msg('');
  var off='GO from the phone is off in Settings \u25b8 Crew & Phones.';
  if(st.remote===false)msg(off);
  else if($('msg').textContent===off)msg('');
  /* A second GO held by the double-GO guard, from anywhere: the console's words (st.goHeld). */
  if(st.goHeld){if(st.goHeld!==lastHeld&&navigator.vibrate)navigator.vibrate(300);msg(st.goHeld);lastHeld=st.goHeld}
  else if(lastHeld){if($('msg').textContent===lastHeld)msg('');lastHeld=''}
  /* The PIN screen, while the show has one: STOP stays on it (Q323). */
  if(st.pin&&!unlocked&&$('lock').className!=='show')askPin('');
  $('go').textContent=st.paused?'GO (paused)':'GO';
  rig(canRig());statusList();padLabels();showHit();
  /* A note changes no output: the show's PIN only, not GO from the phone. */
  if(window.QWalk)QWalk.paint(st,unlocked,send)}
/* Teaching's held output, Blind and Solo (Design): what the console's footer and Show Tree say. */
function rig(ok){
  var h=st.held,t=[];
  $('teach').style.display=st.teaching?'inline':'none';
  if(h){if(h.output)t.push('real output held');
    if(h.last)t.push('show control out '+h.last);else if(h.showControl)t.push('show control out held ('+h.showControl+')')}
  $('held').textContent=st.teaching?'Teaching'+(t.length?': '+t.join(' · '):''):'';
  $('blindchip').style.display=st.blind?'inline':'none';
  var design=st.mode==='DESIGN',pv=st.preview,layers=(pv&&pv.layers)||[],on=null;
  $('rigrow').style.display=design&&st.remote?'flex':'none';
  $('blind').disabled=!ok||!design;$('blind').className=st.blind?'on':'';
  $('blind').textContent=st.blind?'BLIND ON':'BLIND';
  layers.forEach(function(l){if(l.id===pv.solo)on=l});
  ['solo','soloprev','solonext'].forEach(function(i){$(i).disabled=!ok||!design||!layers.length});
  $('solo').className=on?'on':'';
  $('solo').textContent=on?'SOLO: '+on.name:'SOLO';
  $('solo').title=layers.length?'Solo a layer of cue '+(pv.num?pv.num+' ':'')+(pv.name||''):'Solo: play a cue in the Show Tree preview first'}
var mrows={},touching={};
function masters(ok){
  var list=st.masters||[],box=$('mlist'),seen={};
  $('masters').style.display=list.length?'block':'none';
  list.forEach(function(m){
    seen[m.id]=1;
    var r=mrows[m.id];
    if(!r){
      var d=document.createElement('div');d.className='mrow';
      var n=document.createElement('span');
      var i=document.createElement('input');i.type='range';i.min=0;i.max=100;
      var o=document.createElement('output');
      i.oninput=function(){o.textContent=i.value+'%';send('QLC+RUN|master|'+m.id+'|'+i.value)};
      i.onpointerdown=function(){touching[m.id]=1};
      i.onpointerup=i.onpointercancel=function(){delete touching[m.id]};
      d.appendChild(n);d.appendChild(i);d.appendChild(o);box.appendChild(d);
      r=mrows[m.id]={d:d,n:n,i:i,o:o}}
    r.n.textContent=m.name;r.i.disabled=!ok;
    if(!touching[m.id]){r.i.value=m.level;r.o.textContent=m.level+'%'}});
  Object.keys(mrows).forEach(function(k){if(!seen[k]){box.removeChild(mrows[k].d);delete mrows[k]}})}
function askPin(err){$('lock').className='show';$('pinerr').textContent=err||'';}
var NOLINK='NO LINK: GO is not sent. Reconnecting\u2026';
function send(t){if(ws&&ws.readyState===1)ws.send(t)}
function gone(){$('dot').className='';ws=null;stamp=null;heard=-1;
    if(stopSending)stopNotDone('STOP NOT CONFIRMED','Stop not confirmed: the connection to the console dropped. Stop from the laptop.');setTimeout(connect,retry);retry=Math.min(retry*2,8000)}
/* Twice a second: ask for the clock, say when the link goes or comes back,
   and give up on a socket the Wi-Fi left open (a new one is made). */
function beat(){
  if(ws&&ws.readyState===1)send('QLC+RUN|beat');
  var now=linked();if(now!==wasLinked){wasLinked=now;if(st.remote!==undefined)paint()}
  if(ws&&stamp!==null&&performance.now()-heard>4000){var dead=ws;
    dead.onopen=dead.onclose=dead.onerror=dead.onmessage=null;try{dead.close()}catch(e){}
    gone();msg(NOLINK)}}
setInterval(beat,500);
function connect(){
  var u=(location.protocol==='https:'?'wss://':'ws://')+location.host+'/qlcplusWS';
  ws=new WebSocket(u);
  ws.onopen=function(){retry=500;$('dot').className='on';send('QLC+RUN|beat');send('QLC+RUN|hello');
    var p=load('pin');if(p)send('QLC+RUN|pin|'+p)};
  ws.onclose=gone;
  ws.onerror=function(){try{ws.close()}catch(e){}};
  ws.onmessage=function(e){
    var p=String(e.data).split('|');
    if(p[0]!=='RUN')return;
    heard=performance.now();
    if(p[1]==='beat'){stamp=p[2];seen=true;if(!wasLinked)beat();return}
    if(p[1]==='state'){try{st=JSON.parse(p.slice(2).join('|'))}catch(x){return}paint()}
    else if(p[1]==='pin'){
      if(p[2]==='ok'){unlocked=true;$('lock').className='';$('pin').value='';store('pin',pendingPin||load('pin'));paint()}
      else if(p[2]==='locked'){unlocked=false;askPin('Too many tries. Trying yours again in half a minute.');
        /* The PIN kept here may well be right: kept, and tried again. */
        setTimeout(function(){var p=pendingPin||load('pin');if(p&&!unlocked)send('QLC+RUN|pin|'+p)},30000)}
      else{unlocked=false;pendingPin='';store('pin',null);askPin('Wrong PIN.')}}
    else if(p[1]==='ack'){
      if(p[2]==='alloff'){stopAck(p[3]);return}
      if(p[2]==='note'&&window.QWalk){QWalk.ack(p[3]);if(p[3]!=='needpin')return}
      if(p[3]==='late')msg('Too late: that was pressed a while ago, so it was not played. Press again.');
      else if(p[3]==='refused')msg('Refused: GO from the phone is off.');
      else if(p[3]==='needpin'){unlocked=false;askPin('')}
      else if(p[3]==='nothing'&&p[2]==='solo')msg('Solo needs a cue playing in the Show Tree preview.');
      else if(p[3]==='nothing')msg(st.goHeld||'Nothing to play.');
      else if(p[3]==='design')msg('Hits fire in Operate: switch the console to Operate.');
      else if(p[3]==='operate')msg('Blind and Solo are for Design: the show is running.');
      else msg('')}}}
var pendingPin='';
$('pinok').onclick=function(){pendingPin=$('pin').value;send('QLC+RUN|pin|'+pendingPin)};
$('pin').onkeydown=function(e){if(e.key==='Enter')$('pinok').onclick()};
/* What moves the show carries its time; what stops it always goes. */
var TIMED={go:1,back:1,subgo:1,subback:1,resume:1,hit:1,standby:1};
function cmd(c){
  if(!TIMED[c.split('|')[0]]){send('QLC+RUN|'+c);return}
  if(!linked()){msg(NOLINK);return}
  send(stamp===null?'QLC+RUN|'+c:'QLC+RUN|at|'+stamp+'|'+c)}
$('go').onclick=function(){cmd('go');if(navigator.vibrate)navigator.vibrate(30)};
$('back').onclick=function(){cmd('back')};
$('subgo').onclick=function(){cmd('subgo')};
$('subback').onclick=function(){cmd('subback')};
$('hold').onclick=function(){cmd(st.paused?'resume':'pause')};
$('blind').onclick=function(){cmd('blind|toggle')};
$('solo').onclick=function(){cmd('solo|toggle')};
$('soloprev').onclick=function(){cmd('solo|prev')};
$('solonext').onclick=function(){cmd('solo|next')};
/* Two taps, on the page or on its PIN screen (Q323: STOP needs no PIN). */
function stopTap(b){
  if(b.className==='armed'){b.className='';b.textContent='STOP';clearTimeout(armedTimer);cmd('stop');return}
  b.className='armed';b.textContent='TAP AGAIN TO STOP';
  armedTimer=setTimeout(function(){b.className='';b.textContent='STOP'},2000)}
$('stop').onclick=function(){stopTap($('stop'))};
$('lockstop').onclick=function(){stopTap($('lockstop'))};
function statusList(){
  var list=st.status||[],box=$('slist');while(box.firstChild)box.removeChild(box.firstChild);
  list.forEach(function(e){var d=document.createElement('div');d.className=e.level;d.textContent=e.text;box.appendChild(d)});
  $('status').style.display=list.length?'block':'none';
  var sl=$('statusline');sl.style.display=list.length?'block':'none';
  sl.textContent=list.length?list[0].text+(list.length>1?' (+'+(list.length-1)+' more)':''):'';
  sl.className=list.length&&list[0].level==='error'?'error':'';
  $('focuslink').style.display=st.focus?'inline':'none'}
/* The controller: the pad's Run role (PadRun), from the state's map and by
   its rules -- LB + RB held arms and disarms (a latch); a cue command is
   armed + the safety (its guard, LT) held + its button; RT held, armed,
   makes A B X Y and the D-pad the hit buttons; the four together are the emergency stop -- and the remote's own Blind and
   Solo (a.cmd). */
function padAction(r){return (st.pad||{})[r]}
function padLabels(){var l={};for(var r in (st.pad||{}))l[r]=st.pad[r].label;QPad.labels(l)}
var padArmed=false,padStopped=false,stopRefused=false,stopSending=false,stopBanner='',stopTimer=null,
  armT=null,estopDone=false,spent=false;
function showArm(){var e=$('armed');e.style.display=(padArmed||padStopped||stopRefused||stopSending)?'block':'none';
  e.className=padStopped?'stopped':(stopRefused||stopSending)?'refused':'';
  e.textContent=padStopped?'EMERGENCY STOP':stopSending?'SENDING STOP\u2026':stopRefused?stopBanner:'ARMED: LT + A IS GO';showHit()}
/* The page says EMERGENCY STOP only once the console has answered that the
   stop was carried out (RUN|ack|alloff|ok); until then SENDING STOP. A stop
   it could not send, or one refused, says so and why: never a red banner
   for a stop that did not happen. */
function stopNotDone(banner,why){clearTimeout(stopTimer);stopTimer=null;stopSending=false;padStopped=false;
  stopRefused=true;stopBanner=banner;showArm();msg(why);if(navigator.vibrate)navigator.vibrate(600)}
function stopDone(){clearTimeout(stopTimer);stopTimer=null;stopSending=false;stopRefused=false;padStopped=true;
  showArm();msg('');if(navigator.vibrate)navigator.vibrate([150,80,150,80,150])}
function sendStop(){
  var no=stopRefusal();
  if(no){stopNotDone('STOP NOT SENT',no);return}
  if(!(ws&&ws.readyState===1)){stopNotDone('STOP NOT SENT','Stop not sent: the page has lost the console. Stop from the laptop.');return}
  stopSending=true;padStopped=false;stopRefused=false;showArm();cmd('alloff');
  clearTimeout(stopTimer);
  stopTimer=setTimeout(function(){if(stopSending)stopNotDone('STOP NOT CONFIRMED',
    'Stop not confirmed: the console did not answer. Stop from the laptop.')},3000)}
function stopAck(answer){
  /* Only the answer to a stop this page is sending: a late or stray one
     (after the time ran out, or another page's) changes nothing shown. */
  if(!stopSending)return;
  if(answer==='ok'){stopDone();return}
  if(answer==='needpin'){unlocked=false;askPin('')}
  stopNotDone('STOP NOT SENT',answer==='refused'?'Stop not sent: GO from the phone is off on the laptop (Settings \u25b8 Crew & Phones).'
    :answer==='needpin'?'Stop not sent: enter the PIN'
    :'Stop not done: the console refused it. Stop from the laptop.')}
/* Why the page may not send the emergency stop, in plain words; empty when
   it may. The page never shows a stop it did not send. The console says
   what the stop needs (ShowControl's rules): never remote GO (Q256,
   st.stopNeedsRemote false), never the PIN (Q323, st.stopNeedsPin false);
   the server checks the same rules, and its ack is what shows. */
function stopRefusal(){
  if(st.stopNeedsRemote===true&&!st.remote)return 'Stop not sent: GO from the phone is off on the laptop (Settings \u25b8 Crew & Phones).';
  if(st.stopNeedsPin!==false&&st.pin&&!unlocked){askPin('');return 'Stop not sent: enter the PIN'}
  return ''}
/* The hit buttons (RT held), in the console's words (st.hit: PadRun's one
   source), while this pad is armed; nothing when no button has a hit. */
function showHit(){var h=$('padhit'),t=padArmed&&!padStopped&&st.hit?st.hit:'';
  h.textContent=t;h.style.display=t?'block':'none'}
showArm();
function isChord(r){return r==='lb'||r==='rb'||r==='lt'||r==='rt'}
/* A trigger with both bumpers (the stop, or one on its way) spends the
   chord: no arm until both bumpers are up and squeezed afresh. */
function chord(){var a=padAction('lb'),lb=QPad.down('lb'),rb=QPad.down('rb'),tr=QPad.down('lt')||QPad.down('rt');
  if(lb&&rb&&tr)spent=true;else if(!lb&&!rb)spent=false;
  if(!(lb&&rb)||tr||spent||QPad.isOpen()){clearTimeout(armT);armT=null;return}
  if(armT)return;
  armT=setTimeout(function(){armT=null;
    /* The controller test opened inside the chord's time: nothing pressed there arms. */
    if(!(QPad.down('lb')&&QPad.down('rb'))||QPad.down('lt')||QPad.down('rt')||spent||QPad.isOpen())return;
    padArmed=!padArmed;padStopped=false;stopRefused=false;stopSending=false;clearTimeout(stopTimer);showArm();
    if(navigator.vibrate)navigator.vibrate(padArmed?[30,60,30]:150)},(a&&a.hold)||500)}
QPad.on({
  down:function(r){
    if(r==='start'){QPad.toggle(true);return}
    if(isChord(r)){
      if(QPad.down('lb')&&QPad.down('rb')&&QPad.down('lt')&&QPad.down('rt')){
        clearTimeout(armT);armT=null;spent=true;
        if(!estopDone){estopDone=true;padArmed=false;sendStop()}
        return}
      chord();return}
    /* RT held: A B X Y and the D-pad are the hit buttons, as on the console's
       pad. RT alone does nothing; with LT too, nothing goes (which was meant?). */
    if(QPad.down('rt')&&/^(a|b|x|y|dpad_(up|down|left|right))$/.test(r)){
      if(!padArmed){msg('Not armed: hold LB and RB.');return}
      if(QPad.down('lt')){msg('LT and RT are both held: let one go.');return}
      var hit=(st.hits||[]).filter(function(x){return x.pad===r})[0];
      if(!hit){msg('No hit on RT + '+r.replace('dpad_','D-pad ').replace(/^.$/,function(k){return k.toUpperCase()})+' here.');if(navigator.vibrate)navigator.vibrate(300);return}
      if(canSend())cmd('hit|'+hit.id);
      return}
    var a=padAction(r);if(!a||a.do==='arm'||a.do==='hold')return;
    if(!padArmed){msg('Not armed: hold LB and RB.');return}
    if(a.guard&&!QPad.down(a.guard)){msg('Hold '+a.guard.toUpperCase()+' with it.');return}
    if(!(a.remote?canRig():canSend()))return;
    cmd(a.cmd||a.do);
    if(a.do==='go'&&navigator.vibrate)navigator.vibrate(30)},
  up:function(r){if(isChord(r)){estopDone=false;chord()}},
  pad:function(p){if(!p&&padArmed){padArmed=false;showArm();msg('Disarmed: the controller went away.')}}});
$('testbtn').onclick=function(){QPad.toggle(true)};
$('qpadclose').onclick=function(){QPad.toggle(false)};
if(navigator.wakeLock){var hold=function(){navigator.wakeLock.request('screen').then(function(l){wake=l}).catch(function(){})};
  hold();document.addEventListener('visibilitychange',function(){if(!document.hidden)hold()})}
connect();
})();
</script></body></html>
)HTML";

QString WebAccessRun::html()
{
    return QString::fromUtf8(kHead) + WebAccessGamepad::testPanelHtml()
         + QStringLiteral("<script>") + WebAccessGamepad::script() + QStringLiteral("</script>")
         + QString::fromUtf8(kWalkScript) + QString::fromUtf8(kScript);
}
