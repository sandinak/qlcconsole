/*
  Q Light Controller Plus - qlcconsole
  webaccesscallspage.cpp

  The stage manager's view (docs/design/CREW_CALLS.md): one self-contained
  document, served at /calls. Phone or iPad. Every word from the show goes
  in with textContent, never as HTML.

  It shows the cue on stage, the next one with what each station and hazard
  spotter has answered, and what is coming; on an iPad the calling script
  or every cue beside them. It only looks: the page sends who it is, the
  PIN and its heartbeat, and nothing else.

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

#include "webaccesscalls.h"

static const char kPage[] = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<meta name="theme-color" content="#101214">
<title>qlcconsole Calls</title>
<style>
:root{color-scheme:dark;--bg:#101214;--card:#1b1f23;--fg:#eceff1;--dim:#9aa6b0;--go:#2e9e4f;--go2:#38c161;--warn:#e0a21b;--stop:#c0392b;--red:#ff7b6b;--line:#2b3238}
*{box-sizing:border-box;min-width:0;-webkit-tap-highlight-color:transparent}
html,body{margin:0;height:100%;background:var(--bg);color:var(--fg);font:16px/1.4 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif}
body{display:flex;flex-direction:column;height:100vh;height:100dvh;overflow:hidden;gap:10px;padding:calc(12px + env(safe-area-inset-top)) calc(14px + env(safe-area-inset-right)) calc(12px + env(safe-area-inset-bottom)) calc(14px + env(safe-area-inset-left))}
button{font:inherit;color:inherit}
:focus-visible{outline:3px solid #7ab8ff;outline-offset:-3px}
header{display:flex;align-items:center;gap:10px;font-size:15px}
header b{font-size:17px;white-space:nowrap}
#dot{width:12px;height:12px;border-radius:50%;background:var(--stop);flex:none}
#dot.on{background:var(--go2)}
#song{flex:1;color:var(--dim);white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
#clock{font-variant-numeric:tabular-nums;font-weight:700;white-space:nowrap}
.chip{font-size:12px;font-weight:800;letter-spacing:.05em;padding:3px 9px;border-radius:99px;background:var(--line);color:var(--dim);white-space:nowrap}
.chip.live{background:#c62828;color:#fff}
.chip:empty{display:none}
#nolink{display:none;text-align:center;font-size:20px;font-weight:800;letter-spacing:.06em;color:#fff;background:var(--stop);border-radius:12px;padding:10px 8px}
#nolink.show{display:block}
#main{flex:1;min-height:0;display:grid;grid-template:1fr/1fr;gap:12px}
/* Red so far from anything to press is only this: what it says may be old. */
#main.stale #cues{opacity:.4;filter:grayscale(1)}
#cues{display:flex;flex-direction:column;gap:10px;min-height:0;overflow:auto}
#cues>*{flex:none}
.k{font-size:13px;font-weight:700;letter-spacing:.06em;color:var(--dim);display:flex;justify-content:space-between;gap:10px;align-items:baseline;text-transform:uppercase}
.k .p{letter-spacing:0;text-transform:none;text-align:right}
#osong{letter-spacing:0;text-transform:none;color:#a9d8b8}
#on{border:1px solid #28563a;background:#12241a;border-radius:16px;padding:10px 14px}
#on .k{color:var(--go2)}
h1,h2{margin:2px 0 0;line-height:1.15;overflow-wrap:anywhere}
h1 i,h2 i{font-style:normal;color:#ffffffb0;font-weight:600;margin-right:.35em}
#oname{font-size:21px}
ul{list-style:none;margin:0;padding:0}
#did{margin-top:6px}#did:empty{display:none}
#did li{display:flex;gap:10px;justify-content:space-between;padding:3px 0}
#did b{flex:none;white-space:nowrap}
#did .mv{color:#ffd675}
#next{border:2px solid var(--warn);background:#2c2207;border-radius:18px;padding:12px 14px 8px}
#next .k{color:var(--warn);font-size:14px}
#nname{font-size:32px}
#note{font-size:18px;margin:6px 0 0;color:#ffe7b0;overflow-wrap:anywhere}#note:empty{display:none}
#subn{margin:6px 0 0;font-weight:700;color:#a9d8b8;overflow-wrap:anywhere}#subn:empty{display:none}
.rows{margin-top:10px}.rows:empty{display:none}
.rows li{display:grid;grid-template-columns:1fr auto;gap:0 12px;align-items:center;border-top:1px solid #584715;padding:9px 0}
.rows .t{font-size:20px;font-weight:700;line-height:1.2;overflow-wrap:anywhere}
.rows .s{font-size:15px;color:#d8c48f}
#subrows{margin-top:4px}#subrows li{border-color:#28563a}#subrows .s{color:#a9d8b8}
.rows .w{grid-row:1/3;grid-column:2;font-size:15px;font-weight:800;padding:7px 11px;border-radius:10px;border:2px solid transparent;white-space:nowrap;text-align:center}
/* Green, filled: a station stands by. A hazard's colours are the console's
   and its spotter's phone's: armed is yellow, green only where it can't fire. */
.w.ok{background:#23803f;color:#fff}
.w.armed{background:#ffd600;color:#101214}
.w.safe{border-color:#6fd08a!important;color:#6fd08a}
.w.wait{border-color:var(--warn)!important;color:#ffd675}
.w.none,.w.later{border:2px dashed #7c7254!important;color:#d8cfae}
.w.bad{background:#5a1710;border-color:var(--red)!important;color:#ffd9d3}
#nothing{margin:10px 0 4px;color:#d8c48f}#nothing:empty{display:none}
#coming .k{margin-bottom:6px}
#up{display:flex;flex-direction:column;gap:6px}
#up li{background:var(--card);border:1px solid var(--line);border-radius:12px;padding:8px 12px;display:grid;grid-template-columns:auto 1fr auto;gap:0 10px;align-items:baseline}
#up li.h{background:none;border:0;color:var(--dim);font-weight:700;font-size:14px;padding:4px 2px 0;display:block}
.n{font-weight:700;color:var(--dim);font-variant-numeric:tabular-nums}
.nm{font-weight:700;font-size:17px;overflow-wrap:anywhere}
.a{font-size:13px;color:var(--dim)}
.c{grid-column:2/4;font-size:15px;color:#ffd675;overflow-wrap:anywhere}
.c.nt{color:var(--dim)}
#left{display:none;position:relative;min-height:0;flex-direction:column;background:#15181b;border:1px solid var(--line);border-radius:18px;overflow:hidden}
#tabs{display:flex;gap:4px;padding:8px;border-bottom:1px solid var(--line)}
#tabs button{font-weight:700;min-height:44px;padding:0 18px;border:0;border-radius:10px;background:none;color:var(--dim)}
#tabs button[aria-pressed=true]{background:var(--line);color:var(--fg)}
#pane{flex:1;min-height:0;overflow:auto;position:relative;-webkit-overflow-scrolling:touch}
@media (prefers-reduced-motion:no-preference){#pane{scroll-behavior:smooth}}
#tonow{display:none;position:absolute;right:12px;bottom:12px;min-height:48px;padding:0 18px;border-radius:24px;border:1px solid var(--go2);background:#12241a;color:#a9d8b8;font-weight:700}
#tonow.show{display:block}
.ln{display:grid;grid-template-columns:190px 1fr;gap:16px;padding:7px 18px 7px 12px;font-size:20px;line-height:1.45}
.ln p{margin:0;white-space:pre-wrap;overflow-wrap:anywhere}.ln.head p{font-weight:800;font-size:22px;padding-top:10px}
.ln .m{font-size:14px;line-height:1.3;display:flex;flex-direction:column;gap:3px;align-items:flex-end;padding-top:3px;text-align:right}
.m span{padding:3px 9px;border-radius:8px;border:1px solid var(--line);color:var(--dim);overflow-wrap:anywhere}
.m span.g{font-weight:700;color:var(--fg)}
.ln.nx{background:#2c2207}.ln.now{background:#12241a}.ln.past,.rl.past{opacity:.5}
.m span.now{background:#23803f;border-color:var(--go2);color:#fff}
.m span.nx{background:var(--warn);border-color:var(--warn);color:#1b1402}
.m span.q.nx{background:none;color:#ffd675}
.rl{display:grid;grid-template-columns:70px 1fr auto;gap:2px 12px;padding:10px 16px;border-bottom:1px solid #20262b}
.rl.h{display:block;font-weight:800;background:var(--bg)}
.rl .nm{font-size:19px}.rl .c{font-size:16px}
.rl.now{background:#12241a}.rl.nx{background:#2c2207}
.why{padding:18px;margin:0;color:var(--dim);max-width:44ch}
#lock{position:fixed;inset:0;z-index:2;background:rgba(10,12,14,.97);display:none;flex-direction:column;justify-content:center;align-items:center;gap:14px;padding:24px}
#lock.show{display:flex}
#lock>*{width:100%;max-width:420px}
#lock p{margin:0;text-align:center;color:var(--dim)}
#lock input{font:inherit;font-size:32px;text-align:center;letter-spacing:.3em;padding:14px;border-radius:14px;border:1px solid var(--line);background:var(--card);color:var(--fg)}
#pinerr{text-align:center;color:var(--warn);min-height:1.4em}
#pinok{font-weight:700;min-height:64px;border-radius:16px;border:1px solid var(--line);background:var(--card)}
@media (max-width:599px){#song{visibility:hidden}}
@media (min-width:600px){
 #osong{display:none}
 body{padding:calc(14px + env(safe-area-inset-top)) calc(16px + env(safe-area-inset-right)) calc(14px + env(safe-area-inset-bottom)) calc(16px + env(safe-area-inset-left))}
 header{font-size:18px;gap:14px}header b,#clock{font-size:21px}
 #nname{font-size:38px}#next{padding:16px 18px 10px}
}
/* A phone on its side: on stage and coming up beside the next cue. */
@media (min-width:600px) and (max-height:499px){
 #cues{display:grid;grid-template:auto 1fr/1fr 1.2fr;align-content:start}
 #next{grid-column:2;grid-row:1/3;align-self:start}#nname{font-size:30px}
}
@media (min-width:600px) and (max-width:899px) and (min-height:500px){
 #main{grid-template:auto 1fr/1fr}
 #left{display:flex;order:2}#cues{max-height:56vh}#coming{display:none}
}
@media (min-width:900px) and (min-height:500px){
 #main{grid-template:1fr/1.18fr 1fr}
 #left{display:flex}
}
</style></head><body>
<header><span id="dot"></span><b>Stage manager</b><span id="song"></span><span id="clock"></span><span class="chip" id="mode"></span></header>
<div id="nolink" role="alert">NO LINK, THIS MAY BE OLD</div>
<div id="main">
<div id="left"><div id="tabs"><button id="tscript" type="button">Script</button><button id="tlist" type="button">All cues</button></div>
<div id="pane" tabindex="0" aria-label="The calling script, or every cue"></div><button id="tonow" type="button">Back to now</button></div>
<div id="cues">
<section id="on"><div class="k"><span>On stage <span id="osong"></span></span><span class="p" id="age"></span></div><h2 id="oname"></h2><ul id="did"></ul><p id="subn"></p><ul id="subrows" class="rows"></ul></section>
<section id="next"><div class="k"><span id="nk">Next</span><span class="p" id="wait"></span></div><h1 id="nname"></h1><p id="note"></p><ul id="rows" class="rows"></ul><p id="nothing"></p></section>
<section id="coming"><div class="k"><span>Coming up</span></div><ul id="up"></ul></section>
</div></div>
<div id="lock"><p>Give the crew PIN to see the calls. (If the console has none set, it must set one first: Settings, Crew &amp; Phones.)</p>
<input id="pin" type="password" inputmode="numeric" pattern="[0-9]*" maxlength="8" autocomplete="off" placeholder="PIN" aria-label="Crew PIN">
<div id="pinerr" role="status"></div><button id="pinok" type="button">Unlock</button></div>
<script>
(function(){
var $=function(i){return document.getElementById(i)};
var ws=null,st={locked:true},book={},retry=500,heard=-1,since=0,onAt=0;
var QUIET=1500,GONE=3000,shut=false,pinAt=-1e9;
function load(k){try{return sessionStorage.getItem(k)}catch(e){return null}}
function save(k,v){try{if(v===null)sessionStorage.removeItem(k);else sessionStorage.setItem(k,v)}catch(e){}}
/* The QR opens /calls?w=<show>: kept for this tab, off the address bar. */
(function(){try{var w=new URLSearchParams(location.search).get('w');
 if(w){save('callsshow',w);history.replaceState(null,'',location.pathname)}}catch(e){}})();
function send(t){if(ws&&ws.readyState===1)ws.send(t)}
function clear(e){while(e.firstChild)e.removeChild(e.firstChild)}
function el(tag,cls,text){var e=document.createElement(tag);if(cls)e.className=cls;if(text!==undefined)e.textContent=text;return e}
function linked(){return !!ws&&ws.readyState===1&&!shut&&heard>=0&&performance.now()-heard<QUIET}
function givePin(){var p=load('crewpin');if(p){pinAt=performance.now();send('QLC+CREW|pin|'+p)}}
function title(h,c,other){clear(h);h.textContent='';if(!c){h.textContent=other;return}
 if(c.num)h.appendChild(el('i','',c.num));h.appendChild(el('span','',c.name||''))}
/* ---- What is on, next and coming ---- */
function cueLine(c){return c.line?el('span','c',c.line):c.note?el('span','c nt',c.note):null}
function fill(id,rows){var r=$(id);clear(r);
 rows.forEach(function(c){var l=el('li');l.appendChild(el('span','t',c.say));l.appendChild(el('span','w '+c.st,c.word));
  l.appendChild(el('span','s',c.who));r.appendChild(l)})}
function draw(){
 $('lock').className=st.locked?'show':'';
 if(st.locked){label();return}
 var on=st.on,nx=st.next;
 $('song').textContent=[st.list,st.song].filter(Boolean).join(' · ');
 $('osong').textContent=on&&st.song?'· '+st.song:'';
 title($('oname'),on,st.held?'A deleted cue, held until GO':'Nothing yet');
 var d=$('did');clear(d);
 (on&&on.did||[]).forEach(function(c){var l=el('li');l.appendChild(el('span','',c.who+': '+c.say));
  if(c.move)l.appendChild(el('b',c.move===1?'mv':'',c.move===1?'Moving…':'Done ✓'));d.appendChild(l)});
 (st.moves||[]).forEach(function(c){var l=el('li');l.appendChild(el('span','',c.who+': '+c.say+(c.cue?', called in cue '+c.cue:'')));
  l.appendChild(el('b','mv','Moving…'));d.appendChild(l)});
 $('nk').textContent=nx&&nx.auto?'Next, '+nx.auto:'Next';
 $('wait').textContent=nx&&st.wait||'';
 title($('nname'),nx,st.none?'No cue list':'End of the list');
 $('note').textContent=nx&&nx.note||'';
 var rows=nx&&nx.rows||[],sub=on&&on.sub;
 fill('rows',rows);
 $('subn').textContent=sub?'Sub GO next: '+sub.num+' '+(sub.name||''):'';
 fill('subrows',sub&&sub.rows||[]);
 $('nothing').textContent=st.none?st.none:!nx||rows.length?'':nx.auto?'Nothing to call: it follows on by itself.':'No crew calls. Lights only.';
 var u=$('up'),song=nx&&nx.song;clear(u);
 (st.later||[]).forEach(function(c){
  if(c.song&&c.song!==song){u.appendChild(el('li','h',c.song));song=c.song}
  var l=el('li');l.appendChild(el('span','n',c.num));l.appendChild(el('span','nm',c.name||''));l.appendChild(el('span','a',c.auto||''));
  var w=cueLine(c);if(w)l.appendChild(w);u.appendChild(l)});
 $('coming').style.display=(st.later||[]).length?'':'none';
 mark();label()}
/* ---- The script, or every cue, beside them (an iPad) ---- */
var view=load('callsview')||'',items=[],order={},marked=null;
function drawBook(){
 var p=$('pane'),s=book.script,cues=book.cues||[],v=view||(s?'script':'list');
 clear(p);items=[];order={};marked=null;
 cues.forEach(function(c,i){order[c.id]=i});
 $('tscript').setAttribute('aria-pressed',v==='script');$('tlist').setAttribute('aria-pressed',v!=='script');
 if(v==='script'){
  if(!s)p.appendChild(el('p','why','This cue list has no calling script. Paste or load one on the console: Show Tree, the cue list’s page, Calling Script…'));
  (s?s.lines:[]).forEach(function(l){
   var e=el('div','ln'+(l[1]?' head':'')),m=el('div','m'),it={e:e,base:e.className,go:[],q:[],marks:[]};
   l[2].forEach(function(k){var b=el('span',k[1]?'g':'q',(k[1]?'GO ':'Standby ')+k[2]+(k[1]&&k[3]?' '+k[3]:''));
    it.marks.push([b,k[0]]);(k[1]?it.go:it.q).push(k[0]);m.appendChild(b)});
   e.appendChild(m);e.appendChild(el('p','',l[1]?l[0].replace(/^#+\s*/,''):l[0]));p.appendChild(e);items.push(it)})}
 else{var song='';
  if(!cues.length)p.appendChild(el('p','why','No cues yet.'));
  cues.forEach(function(c){
   if(c.song&&c.song!==song){song=c.song;p.appendChild(el('div','rl h',song))}
   var e=el('div','rl');e.appendChild(el('span','n',c.num));e.appendChild(el('span','nm',c.name||''));e.appendChild(el('span','a',c.auto||''));
   var w=cueLine(c);if(w)e.appendChild(w);p.appendChild(e);items.push({e:e,base:'rl',go:[c.id],q:[],marks:[]})})}
 mark()}
function at(ids){return ids.some(function(i){return st.on&&i===st.on.id})?' now':ids.some(function(i){return st.next&&i===st.next.id})?' nx':''}
/* The last line called: this cue's, or with none placed for it the one before's. */
function nowLine(){var here=st.on?order[st.on.id]:undefined,best=-1,line=-1;if(here===undefined)return -1;
 items.forEach(function(it,i){it.go.forEach(function(c){var o=order[c];if(o!==undefined&&o<=here&&o>=best){best=o;line=i}})});return line}
var follow=-1;
function mark(){
 var now=nowLine(),key=(st.on?st.on.id:'')+'|'+(st.next?st.next.id:'');
 if(marked===key)return;
 var first=-1;
 items.forEach(function(it,i){var c=at(it.go);it.e.className=it.base+(c||(i<now?' past':''));
  if(c===' nx'&&first<0)first=i;
  it.marks.forEach(function(m){var isGo=it.go.indexOf(m[1])>=0&&m[0].textContent.indexOf('GO ')===0;m[0].className=(isGo?'g':'q')+at([m[1]])})});
 marked=key;follow=now>=0?now:first;toNow()}
function toNow(){var p=$('pane'),it=items[follow];if(it)p.scrollTop=Math.max(0,it.e.offsetTop-p.clientHeight*.28);else p.scrollTop=0;away()}
/* Scrolled off to read ahead: it stays there until the next cue, and one tap brings it back. */
function away(){var p=$('pane'),it=items[follow],off=!!it&&(it.e.offsetTop+it.e.offsetHeight<p.scrollTop||it.e.offsetTop>p.scrollTop+p.clientHeight);
 $('tonow').className=off?'show':''}
var awayTimer=null;
$('pane').addEventListener('scroll',function(){clearTimeout(awayTimer);awayTimer=setTimeout(away,150)});
$('tonow').onclick=toNow;
function pick(v){view=v;save('callsview',v);drawBook()}
$('tscript').onclick=function(){pick('script')};
$('tlist').onclick=function(){pick('list')};
/* ---- The clock, how long the cue has been on, the link ---- */
function two(n){return(n<10?'0':'')+n}
function label(){var ok=linked(),live=st.mode==='LIVE'||st.mode==='REHEARSAL';
 $('nolink').className=ok||st.locked?'':'show';$('dot').className=ok?'on':'';$('main').className=ok?'':'stale';
 $('mode').textContent=ok?(st.mode||''):(st.mode?'WAS '+st.mode:'');$('mode').className=ok&&live?'chip live':'chip';
 var t=new Date();$('clock').textContent=((t.getHours()+11)%12+1)+':'+two(t.getMinutes())+':'+two(t.getSeconds());
 var s=Math.floor((performance.now()-onAt)/1000),h=Math.floor(s/3600),m=Math.floor(s/60)%60;
 $('age').textContent=st.on&&ok?(h?h+':'+two(m):m)+':'+two(s%60):''}
setInterval(label,250);
/* ---- The console ---- */
$('pinok').onclick=function(){var p=$('pin').value;if(p){save('crewpin',p);givePin()}};
$('pin').addEventListener('keydown',function(e){if(e.key==='Enter')$('pinok').onclick()});
setInterval(function(){send('QLC+CREW|beat')},250);
/* Too many tries, by anyone: the PIN kept here may well be right, so it is
   kept and tried again; only a wrong one is forgotten. */
var pinRetry=null;
function pinSaid(w){$('pinerr').textContent=w==='ok'?'':w==='locked'?'Too many tries: trying yours again in half a minute.':'Wrong crew PIN.';
 clearTimeout(pinRetry);
 if(w==='locked')pinRetry=setTimeout(givePin,30000);
 else if(w!=='ok'){save('crewpin',null);shut=false;st={locked:true};draw()}}
/* The Wi-Fi went without closing the socket (as the crew page). */
function dropDead(){if(!ws)return;var t=performance.now()-Math.max(heard,since);
 if(ws.readyState===1?t<GONE:t<2*GONE)return;
 var w=ws,gone=w.onclose;w.onopen=w.onclose=w.onerror=w.onmessage=null;try{w.close()}catch(e){}
 if(gone)gone()}
setInterval(dropDead,500);
function connect(){
 since=performance.now();
 ws=new WebSocket((location.protocol==='https:'?'wss://':'ws://')+location.host+'/qlcplusWS');
 ws.onopen=function(){retry=500;send('QLC+CREW|hello');
  // Which show's QR first, then the PIN: a page the console knows is not one more stranger guessing.
  send('QLC+CREW|calls|'+(load('callsshow')||''));
  givePin()};
 ws.onclose=function(){ws=null;heard=-1;label();setTimeout(connect,retry);retry=Math.min(retry*2,4000)};
 ws.onerror=function(){try{ws.close()}catch(e){}};
 ws.onmessage=function(e){var p=String(e.data).split('|');heard=performance.now();
  if(p[0]!=='CREW')return;
  if(p[1]==='pin'){pinSaid(p[2]);return}
  if(p[1]!=='state'&&p[1]!=='book')return;
  var o;try{o=JSON.parse(p.slice(2).join('|'))}catch(x){return}
  if(p[1]==='book'){book=o;drawBook();return}
  /* A link just back is locked until its PIN is taken, and so is every page
     when the PIN changes: what was here stays, greyed, while ours is tried. */
  if(o.locked&&!st.locked&&load('crewpin')){shut=true;label();if(performance.now()-pinAt>2000)givePin();return}
  shut=false;st=o;onAt=performance.now()-(o.age||0);draw()};
}
if(navigator.wakeLock){var hold=function(){navigator.wakeLock.request('screen').catch(function(){})};
 document.addEventListener('visibilitychange',function(){if(!document.hidden)hold()});hold()}
label();connect();
})();
</script></body></html>
)HTML";

QString WebAccessCalls::html()
{
    return QString::fromUtf8(kPage);
}
