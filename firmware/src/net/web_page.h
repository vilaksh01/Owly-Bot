// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The control page served over Wi-Fi. One file, no outside scripts or fonts, so it works with no
// internet. Once signed in it wears the device's theme, and its owl has the device's mood.
// Everything that comes from the device is written with textContent, never as markup.
#pragma once

static const char PAGE_HTML[] = R"HTML(<!doctype html><html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover"><meta name="color-scheme" content="dark light"><title>Owly</title><style>
:root{--bg:#0b0b0d;--card:#151619;--raised:#222429;--line:#2b2d33;--text:#f4f4f2;--dim:#93959d;--accent:#ff3b30}
@media(prefers-color-scheme:light){:root{--bg:#f3f3f1;--card:#fff;--raised:#ececea;--line:#e2e2de;--text:#111214;--dim:#66686f}}
:root.dark{--bg:#0b0b0d;--card:#151619;--raised:#222429;--line:#2b2d33;--text:#f4f4f2;--dim:#93959d}
:root.light{--bg:#f3f3f1;--card:#fff;--raised:#ececea;--line:#e2e2de;--text:#111214;--dim:#66686f}
:root.paper{--bg:#e9e7df;--card:#f4f2ea;--raised:#dedcd3;--line:#b9b7ae;--text:#111;--dim:#4c4c48;--accent:#111}
*{box-sizing:border-box;margin:0;padding:0}
body{font:15px/1.45 -apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,sans-serif;background:var(--bg);color:var(--text);-webkit-font-smoothing:antialiased}
main,header,nav{max-width:920px;margin:0 auto;padding:0 16px}
header{display:flex;align-items:center;justify-content:space-between;padding-top:18px}
.brand{font-size:19px;font-weight:700;letter-spacing:.22em}.brand i{font-style:normal;color:var(--accent)}
.status{font-size:13px;color:var(--dim)}
.stage{background:#0c0c0e;border-radius:18px;padding:16px;margin-bottom:12px;display:flex;flex-direction:column;align-items:center}
.stage svg,#login svg{width:100%;max-width:300px;display:block;margin:0 auto}.stage p{color:#93959d;font-size:13px;margin-top:8px}
.owl *{transform-box:fill-box;transform-origin:center;transition:transform .18s ease,opacity .12s}
.owl .iris{fill:var(--accent)}.owl .beak{fill:var(--accent)}:root.paper .owl .iris,:root.paper .owl .beak{fill:#c9c7be}
.owl .spin{animation:spin 1s linear infinite}.owl .z{animation:rise 2.4s linear infinite;opacity:0}.owl .z+.z{animation-delay:.8s}.owl .z+.z+.z{animation-delay:1.6s}
.owl.bounce{animation:bounce .45s ease-in-out infinite alternate}.owl.shake{animation:shake .09s linear infinite alternate}
@keyframes spin{to{transform:rotate(360deg)}}@keyframes rise{0%{opacity:0}30%{opacity:1}100%{opacity:0;transform:translate(34px,-34px)}}
@keyframes bounce{to{transform:translateY(-8px)}}@keyframes shake{to{transform:translateX(5px)}}
@media(prefers-reduced-motion:reduce){.owl,.owl *{animation:none!important;transition:none!important}}
nav{display:flex;gap:4px;position:sticky;top:0;background:var(--bg);padding-top:14px;padding-bottom:10px;z-index:5;overflow-x:auto}
nav button{background:none;color:var(--dim);border-radius:99px;padding:8px 16px;font-weight:600}
nav button.on{background:var(--text);color:var(--bg)}
.tab{display:none}.tab.on{display:block}
.grid{display:grid;gap:12px;grid-template-columns:repeat(auto-fit,minmax(270px,1fr))}
section,.tile{background:var(--card);border:1px solid var(--line);border-radius:18px;padding:18px;margin-bottom:12px}
.grid>section{margin:0}.grid{margin-bottom:12px}
h2{font-size:15px;font-weight:650;margin-bottom:12px}
.hint{color:var(--dim);font-size:13px;margin-top:10px}
.stats{display:grid;gap:12px;grid-template-columns:repeat(3,1fr);margin-bottom:12px}
.tile{margin:0;padding:14px 16px}.tile b{display:block;font-size:26px;font-weight:600;letter-spacing:-.02em}.tile span{font-size:13px;color:var(--dim)}
input,select,textarea,button,a.btn{font:inherit;color:var(--text);background:var(--raised);border:1px solid transparent;border-radius:11px;padding:9px 14px;outline:none}
input:focus,select:focus{border-color:var(--accent)}
input[type=text],input[type=password],input:not([type]){width:100%}
button,a.btn{cursor:pointer;text-decoration:none;display:inline-block;font-weight:550;white-space:nowrap}
button:hover,a.btn:hover{filter:brightness(1.12)}button:active{transform:translateY(1px)}
button.go,a.go{background:var(--accent);color:#fff}
button.quiet{background:none;color:var(--dim);padding:6px 9px}button.quiet:hover{background:var(--raised);color:var(--text)}
button:disabled{opacity:.4;cursor:default}
.row{display:flex;gap:8px;align-items:center;flex-wrap:wrap}.row+.row{margin-top:8px}
.grow{flex:1;min-width:0}.cut{overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.item{display:flex;align-items:center;gap:10px;padding:9px 0;border-top:1px solid var(--line)}.item:first-child{border-top:0}
.ico{width:30px;height:30px;border-radius:9px;background:var(--raised);display:grid;place-items:center;font-size:11px;font-weight:700;color:var(--dim);flex:none}
.seg{display:flex;background:var(--raised);border-radius:11px;padding:3px;gap:2px}
.seg button{padding:5px 11px;background:none;border-radius:9px;font-size:13px;color:var(--dim)}
.seg button.on{background:var(--text);color:var(--bg)}
.drop{border:1.5px dashed var(--line);border-radius:14px;padding:18px;text-align:center;color:var(--dim);cursor:pointer}
.drop.over{border-color:var(--accent);color:var(--text)}
.ide{display:grid;grid-template-columns:200px 1fr;gap:12px}
@media(max-width:680px){.ide{grid-template-columns:1fr}.stats{grid-template-columns:1fr 1fr 1fr}}
#slist button{display:block;width:100%;text-align:left;background:none;border-radius:9px;padding:7px 10px;overflow:hidden;text-overflow:ellipsis}
#slist button.on{background:var(--raised)}
.code{display:flex;background:var(--bg);border:1px solid var(--line);border-radius:12px;overflow:hidden;margin-top:10px}
.code pre,.code textarea{font:13px/20px ui-monospace,SFMono-Regular,Menlo,Consolas,monospace;padding:10px 0;height:380px;margin:0}
.code pre{width:44px;text-align:right;padding-right:10px;color:var(--dim);overflow:hidden;user-select:none;flex:none}
.code textarea{flex:1;background:none;border:0;border-radius:0;resize:none;white-space:pre;overflow:auto;padding-left:6px;tab-size:2}
#log{font:12px/1.6 ui-monospace,SFMono-Regular,Menlo,Consolas,monospace;background:var(--bg);border:1px solid var(--line);border-radius:12px;padding:10px 12px;min-height:64px;max-height:200px;overflow:auto;white-space:pre-wrap;margin-top:10px;color:var(--dim)}
details{margin-top:10px;font-size:13px;color:var(--dim)}summary{cursor:pointer}
code{font:12px ui-monospace,SFMono-Regular,Menlo,Consolas,monospace;color:var(--text);background:var(--raised);border-radius:6px;padding:2px 6px;display:inline-block;margin:3px 2px}
#bar{height:5px;background:var(--raised);border-radius:3px;margin-top:10px;overflow:hidden;display:none}#bar i{display:block;height:100%;width:0;background:var(--accent)}
#toast{position:fixed;left:50%;bottom:22px;transform:translate(-50%,90px);background:var(--text);color:var(--bg);padding:10px 18px;border-radius:99px;font-weight:550;transition:transform .25s ease;max-width:90vw;z-index:20;visibility:hidden}
#toast.on{transform:translate(-50%,0);visibility:visible}
#login{max-width:340px;margin:16vh auto;padding:0 16px;text-align:center}
#login input{font-size:28px;letter-spacing:.4em;text-align:center;margin:18px 0 12px}#login button{width:100%;padding:12px}
[hidden]{display:none!important}
:focus-visible{outline:2px solid var(--accent);outline-offset:2px}
.hero{display:grid;grid-template-columns:minmax(0,1.05fr) minmax(0,1fr);gap:12px;margin-bottom:12px}.hero .stage,.hero .stats{margin:0}
.hero .stats{grid-template-columns:1fr 1fr;align-content:stretch}.hero .tile:last-child{grid-column:span 2}
@media(max-width:680px){.hero{grid-template-columns:1fr}.hero .stats{grid-template-columns:repeat(3,1fr)}.hero .tile:last-child{grid-column:auto}}
.steps h2{display:flex;justify-content:space-between;align-items:center}.meter{height:4px;background:var(--raised);border-radius:2px;margin:2px 0 6px;overflow:hidden}.meter i{display:block;height:100%;background:var(--accent);transition:width .3s}
.step{display:flex;gap:12px;align-items:center;padding:10px 0;border-top:1px solid var(--line)}.step:first-of-type{border-top:0}
.dot{width:22px;height:22px;border-radius:50%;border:2px solid var(--line);display:grid;place-items:center;font-size:12px;font-weight:700;flex:none;color:#fff}
.step.done .dot{background:var(--accent);border-color:var(--accent)}.step.done .what{color:var(--dim)}
.what{flex:1;min-width:0}.what small{display:block;color:var(--dim);font-size:13px}
.lead{color:var(--dim);font-size:14px;margin:-4px 0 14px}
</style>
<div id="login"><div id="doorface"></div><div class="brand">OW<i>LY</i></div><p class="hint">Enter the PIN shown on Owly</p>
<input id="pin" inputmode="numeric" maxlength="6" autocomplete="off"><button class="go" id="open">Connect</button><p class="hint" id="why"></p></div>
<div id="app" hidden>
<header><div class="brand">OW<i>LY</i></div><div class="status" id="stat"></div></header>
<nav id="nav"></nav>
<main>
<div class="tab" id="t-Home">
<div class="hero"><div class="stage"><div id="face"></div><p id="who"></p></div>
<div class="stats"><div class="tile"><b id="bat">-</b><span>Battery</span></div><div class="tile"><b id="links">-</b><span>Connected</span></div><div class="tile"><b id="sd">-</b><span>SD card</span></div></div></div>
<section class="steps" id="setup"><h2><span>Get started <span class="hint" id="setupCount"></span></span><button class="quiet" id="hideSetup">Hide</button></h2><div class="meter"><i id="setupBar"></i></div><div id="steps"></div></section>
<div class="grid">
<section id="computer"><h2>Use with your computer</h2><p class="lead">For coding agents, shortcuts and music titles. One download, once.</p><div id="getbridge"></div></section>
<section><h2>Place and weather</h2><p class="lead">Owly never guesses where you are.</p><div class="row"><input id="city" class="grow" placeholder="Town or city" aria-label="Town or city"><button class="go" id="setcity">Set</button><button class="quiet" id="nocity">Forget</button></div>
<p class="hint" id="placeNote"></p></section>
<section><h2>Say something on Owly</h2><div class="row"><input id="mt" placeholder="Title" aria-label="Title"></div><div class="row"><input id="mb" placeholder="Message" aria-label="Message"></div>
<div class="row"><button class="go" id="send">Show on screen</button></div></section>
</div></div>
<div class="tab" id="t-Cards"><section><h2>Cards</h2><p class="lead">QR codes to hold up for someone: a business card, a website, your token use, your owl.</p><div id="cardlist"></div>
<div class="row" style="margin-top:12px"><select id="newkind" aria-label="Template"></select><button class="go" id="addcard">Add a card</button></div></section></div>
<div class="tab" id="t-Scripts"><div class="ide">
<section><div class="row"><h2 class="grow" style="margin:0">Code</h2><button class="quiet" id="newapp" title="New app">+ App</button><button class="quiet" id="new" title="New script">+ Script</button></div><div id="slist"></div></section>
<section><div class="row"><input id="sname" class="grow" placeholder="name.lua"><label id="livebox" hidden><input type="checkbox" id="live" checked> Live</label><label id="bootbox" hidden><input type="checkbox" id="boot"> Run at start</label><button id="save">Save</button><button class="go" id="run">Run</button><button id="stop">Stop</button><button class="quiet" id="del">Delete</button></div>
<div class="code"><pre id="nums">1</pre><textarea id="code" spellcheck="false" autocapitalize="off" autocomplete="off"></textarea></div>
<div id="log">Output appears here.</div>
<details><summary>What a script can do</summary><div id="api"></div></details>
<p class="hint">Ctrl or Cmd with S saves, with Enter runs.</p></section></div></div>
<div class="tab" id="t-Files">
<section><div class="row"><button id="up">Up</button><span class="grow cut" id="path"></span><button id="mkdir">New folder</button></div>
<div id="files" style="margin:10px 0"></div><div class="drop" id="drop">Drop files here, or click to choose</div><input type="file" id="pick" multiple hidden></section>
<div class="grid">
<section><h2>Apps</h2><button id="addapp">Add .lua or .png</button><input type="file" id="appfile" accept=".lua,.png" multiple hidden><p class="hint">Apps appear in Owly's gallery. A .png with the same name is its icon.</p></section>
<section><h2>Screenshots</h2><button id="shot">Take one</button><img id="peek" hidden alt="Screenshot" style="display:block;max-width:100%;margin-top:12px;border-radius:12px"><p class="hint">Saved on the card in Pictures/Screenshots. Take one here, or with the camera in the quick panel.</p></section>
<section><h2>Wallpapers</h2><button id="addwall">Add photos</button><input type="file" id="wall" accept="image/*" multiple hidden><p class="hint">Fitted to the screen here. Pick one under Settings, Display.</p></section>
</div></div>
<div class="tab" id="t-Settings">
<section><h2>Device</h2><div id="set"></div></section>
<section><h2>Wi-Fi to join</h2><div class="row"><input id="ssid" class="grow" placeholder="Network name"><input id="pass" class="grow" type="password" placeholder="Password"><button class="go" id="wifi">Save</button></div><div id="nets"></div></section>
<section><h2>Update Owly</h2><div class="row"><input type="file" id="fw" accept=".bin" class="grow"><button class="go" id="flash">Send</button></div><div id="bar"><i></i></div>
<p class="hint">Then tap Install on Owly. Use a network you trust.</p></section></div>
</main><footer class="hint" style="text-align:center;padding:18px 0">Owly is open source (Apache-2.0) · <a href="https://github.com/vilaksh01/Owly-Bot" target="_blank" rel="noopener">Source and contributors</a></footer></div>
<div id="toast"></div>
<script>
const $=id=>document.getElementById(id);let pin=localStorage.owlyPin||"",dir="/",open="",dirty=false,timer,watching;
const q=o=>new URLSearchParams(o).toString(),form=o=>new URLSearchParams(o||{});
async function api(path,args,body){const r=await fetch("/api/"+path+(args?"?"+q(args):""),{method:body===undefined?"GET":"POST",headers:{"X-Pin":pin},body});
if(!r.ok)throw new Error(await r.text()||r.status);return (r.headers.get("content-type")||"").includes("json")?r.json():r.text()}
function say(t){const e=$("toast");e.textContent=t;e.className="on";clearTimeout(timer);timer=setTimeout(()=>e.className="",2600)}
const safe=fn=>async(...a)=>{try{await fn(...a)}catch(e){say(e.message)}};
function el(tag,text,cls){const e=document.createElement(tag);if(text!==undefined)e.textContent=text;if(cls)e.className=cls;return e}
function btn(text,cls,fn){const b=el("button",text,cls);b.onclick=safe(fn);return b}
const size=n=>n>1e6?(n/1e6).toFixed(1)+" MB":Math.ceil(n/1024)+" KB",join=(a,b)=>(a.endsWith("/")?a:a+"/")+b;

// ---- the owl, drawn as on the device. Moods are numbered as in core/owl_mind.h.
const MOODS=["awake","winkl","happy","blink","surprised","winkr","asleep","angry","sad","focused","side","dizzy","love","yawn","curious","looking","playful","grumpy","hot"];
const SAYS={asleep:"Asleep",angry:"Cross",sad:"A bit low",focused:"Reading along",dizzy:"Dizzy",love:"Delighted",playful:"Playful",grumpy:"Grumpy",hot:"Too warm",yawn:"Sleepy",surprised:"Needs you?",curious:"Curious"};
const eye=(x,side)=>`<g class="eye e${side}"><circle cx="${x}" cy="60" r="44" fill="#17171c"/><g class="open"><circle cx="${x}" cy="60" r="38" fill="#f4f2ec"/>
<g class="look"><circle class="iris" cx="${x}" cy="60" r="21"/><circle cx="${x}" cy="60" r="12" fill="#141418"/><circle cx="${x+6}" cy="52" r="4.5" fill="#fff"/></g>
<path class="heart" fill="var(--accent)" d="M${x} 78l-17-17a10 10 0 0 1 17-10a10 10 0 0 1 17 10z"/><g class="spin">${[10,19,28].map(r=>`<circle cx="${x}" cy="60" r="${r}" fill="none" stroke="var(--accent)" stroke-width="4" stroke-dasharray="${r*4.4} ${r*1.9}"/>`).join("")}</g></g>
<path class="arch" fill="none" stroke="#f4f2ec" stroke-width="7" stroke-linecap="round" d="M${x-26} 66q26 -26 52 0"/><path class="rest" fill="none" stroke="#f4f2ec" stroke-width="7" stroke-linecap="round" d="M${x-26} 58q26 24 52 0"/>
<g class="lid"><path class="mask" fill="#0c0c0e"/><path class="brow" stroke="#f4f2ec" stroke-width="7" stroke-linecap="round"/></g></g>`;
const owlSvg=()=>`<svg class="owl" viewBox="0 0 200 140" role="img" aria-label="Owly">${eye(52,0)}${eye(148,1)}
<path class="beak" d="M100 70c9 0 14 4 13 11c-2 10-7 19-13 26c-6-7-11-16-13-26c-1-7 4-11 13-11z"/><path fill="#000" opacity=".25" d="M100 70c9 0 14 4 13 11c-2 10-7 19-13 26z"/>
<path class="drop" fill="#f4f2ec" d="M192 14c5 8 8 11 8 15a8 8 0 0 1-16 0c0-4 3-7 8-15z"/>${[0,1,2].map(()=>`<text class="z" x="150" y="30" fill="#93959d" font="700 18px sans-serif" font-size="18" font-weight="700">Z</text>`).join("")}</svg>`;
let mood="awake",gaze=[0,0],blinking=false;
function paint(){for(const svg of document.querySelectorAll(".owl")){const m=mood;
svg.classList.toggle("bounce",m==="playful");svg.classList.toggle("shake",m==="angry"||m==="dizzy");
svg.querySelectorAll(".z").forEach(z=>z.style.display=m==="asleep"?"":"none");svg.querySelector(".drop").style.display=m==="hot"?"":"none";
for(const i of [0,1]){const g=svg.querySelector(".e"+i),x=i?148:52,in_=i?x-46:x+46,out=i?x+46:x-46;
const arch=m==="happy"||(m==="winkl"&&!i)||((m==="winkr"||m==="grumpy")&&i===1),rest=m==="asleep"||m==="yawn",shut=arch||rest||m==="blink"||blinking;
g.querySelector(".open").style.opacity=shut?0:1;g.querySelector(".arch").style.opacity=arch?1:0;g.querySelector(".rest").style.opacity=(rest||(shut&&!arch))?1:0;
g.querySelector(".heart").style.display=m==="love"?"":"none";g.querySelector(".spin").style.display=m==="dizzy"?"":"none";g.querySelector(".look").style.display=m==="love"||m==="dizzy"?"none":"";
const cut={angry:[58,20],sad:[20,52],focused:[40,36],side:[48,48],grumpy:[54,38],hot:[40,44]}[m];
const lid=g.querySelector(".lid");lid.style.display=cut&&!shut?"":"none";
if(cut){const top=12,a=top+cut[0],b=top+cut[1];lid.querySelector(".mask").setAttribute("d",`M${in_} 0H${out}V${b}L${in_} ${a}Z`);lid.querySelector(".brow").setAttribute("d",`M${in_} ${a}L${out} ${b}`)}
const lx=m==="side"||m==="grumpy"?-12:m==="angry"?0:gaze[0]*11,ly=m==="sad"||m==="focused"||m==="angry"?9:gaze[1]*9;
g.querySelector(".look").style.transform=`translate(${lx}px,${ly}px) scale(${m==="surprised"?1.2:1})`;
g.style.transform=m==="curious"?`scale(${i?.84:1.08})`:""}}}
for(const id of ["face","doorface"])$(id).innerHTML=owlSvg();paint();
addEventListener("pointermove",e=>{const r=$("app").hidden?$("doorface"):$("face"),b=r.getBoundingClientRect(),k=v=>Math.max(-1,Math.min(1,v/220));gaze=[k(e.clientX-b.x-b.width/2),k(e.clientY-b.y-b.height/2)];paint()});
(function blink(){setTimeout(()=>{blinking=true;paint();setTimeout(()=>{blinking=false;paint();blink()},150)},2200+Math.random()*3800)})();

// ---- setup: the bridge for the system you are on, and what is left to do
const SYSTEM=/iPhone|iPad|Android/i.test(navigator.userAgent)?"phone":/Win/i.test(navigator.platform||navigator.userAgent)?"windows":/Mac/i.test(navigator.platform||navigator.userAgent)?"mac":"linux";
function bridgeBox(){const box=$("getbridge");box.textContent="";
const win=el("a","Windows","btn"),unix=el("a","Mac or Linux","btn");win.href="/bridge/windows";unix.href="/bridge/unix";
if(SYSTEM==="phone"){box.append(el("p","Open this page on your computer. A phone needs nothing: its notifications and music come over Bluetooth.","hint"));return}
const mine=SYSTEM==="windows"?win:unix;mine.className="btn go";mine.textContent="Download for "+(SYSTEM==="windows"?"Windows":SYSTEM==="mac"?"Mac":"Linux");
const more=el("details");more.append(el("summary","Another system"));const r=el("div",undefined,"row");r.append(SYSTEM==="windows"?unix:win);more.append(r);
box.append(el("div",undefined,"row"),el("p",SYSTEM==="windows"?"Windows may warn: choose More info, then Run anyway.":"Then in a terminal: sh install-owly.sh","hint"),more);box.firstChild.append(mine)}
let cardTotal=0,last={};
function steps(s){last=s||last;s=last;const list=[["Open Owly's page",true,"You are here."],["Connect by Bluetooth",s.links>0,"On Owly: Settings > Bluetooth, or Pair a device."],
["Install the bridge",!!s.bridge,"Needed for agents, shortcuts and music titles on a computer."],["Choose your place",!!s.place,"For the weather and the map."],["Make a card",cardTotal>0,"Under Cards."]];
const done=list.filter(x=>x[1]).length;$("setupCount").textContent=done+" of "+list.length;$("setupBar").style.width=100*done/list.length+"%";
$("setup").hidden=done===list.length||localStorage.owlyHideSetup==="1";const box=$("steps");box.textContent="";
list.forEach(([t,ok,why],i)=>{const r=el("div",undefined,"step"+(ok?" done":"")),d=el("span",ok?"\u2713":"","dot"),w=el("div",undefined,"what");w.append(el("b",t),el("small",why));r.append(d,w);box.append(r)})}
$("hideSetup").onclick=()=>{localStorage.owlyHideSetup="1";$("setup").hidden=true};
bridgeBox();
async function status(){const s=await api("status");steps(s);$("bat").textContent=s.battery+"%";$("links").textContent=s.links;$("sd").textContent=s.card?"Ready":"None";
$("stat").textContent="Version "+s.version;place=s.place?{name:s.place,lat:s.lat,lon:s.lon}:null;$("placeNote").textContent=s.place?"Place: "+s.place:"No place yet. Type a town or city.";const root=document.documentElement;root.className=s.look||"";
if(s.accent&&s.look!=="paper")root.style.setProperty("--accent",s.accent);else root.style.removeProperty("--accent");
mood=MOODS[s.mood]||"awake";$("who").textContent=[s.name,SAYS[mood]].filter(Boolean).join(" · ");paint()}
// ---- weather: looked up here, in this browser, then handed to Owly. Only a name or coordinates leave.
let place=null,weatherAt=0;
async function meteo(url){const r=await fetch(url);if(!r.ok)throw new Error("Weather service: "+r.status);return r.json()}
async function sendWeather(p){const j=await meteo("https://api.open-meteo.com/v1/forecast?"+q({latitude:p.lat,longitude:p.lon,forecast_days:1,timezone:"auto",
current:"temperature_2m,weather_code,is_day,wind_speed_10m",daily:"temperature_2m_max,temperature_2m_min,precipitation_probability_max"})),c=j.current,d=j.daily;
await api("weather",null,form({t:Math.round(c.temperature_2m*10),code:c.weather_code,day:c.is_day,hi:Math.round(d.temperature_2m_max[0]),lo:Math.round(d.temperature_2m_min[0]),
rain:Math.round(d.precipitation_probability_max[0]||0),wind:Math.round(c.wind_speed_10m||0)}));weatherAt=Date.now()}
$("setcity").onclick=safe(async()=>{const name=$("city").value.trim();if(!name)return $("city").focus();
const f=((await meteo("https://geocoding-api.open-meteo.com/v1/search?"+q({name,count:1,language:"en",format:"json"}))).results||[])[0];if(!f)throw new Error("No such place");
const p={name:f.name.slice(0,23),lat:f.latitude.toFixed(3),lon:f.longitude.toFixed(3)};await api("place",null,form(p));place=p;await sendWeather(p);$("city").value="";say(p.name);status()});
$("nocity").onclick=safe(async()=>{await api("place",null,form({off:1}));place=null;status()});
setInterval(()=>{if(place&&!document.hidden&&Date.now()-weatherAt>20*60000)sendWeather(place).catch(()=>{})},60000);

// ---- cards: every field of every card, as on Owly. Owly keeps the code readable whatever is chosen here.
const FIELDS=[["title","Title"],["name","Name"],["role","Role"],["org","Company"],["phone","Phone"],["email","Email"],["url","Website"],["note","Note"]],
WANT={0:"title name role org phone email url note",1:"title url",2:"title email",3:"title note",4:"title name url",5:"title url",6:"title name url"};
function pick(opts,value,change){const s=el("select");opts.forEach((o,i)=>{const e=el("option",o);e.value=i;s.append(e)});s.value=value;s.onchange=()=>change(+s.value);return s}
async function cards(){const all=await api("cards"),list=all.cards,box=$("cardlist");box.textContent="";
list.forEach((c,i)=>{const d=el("details"),sum=el("summary",(c.title||all.kinds[c.kind])+(c.name&&!c.title?" - "+c.name:"")+(c.fits?"":" (too long for a code)")),f=el("div");f.style.cssText="display:grid;gap:8px;margin:10px 0";d.append(sum,f);
const state={...c,hue:c.look>>1,tone:c.look&1};
const sel=(label,opts,key)=>{const r=el("label",label+" ");r.append(pick(opts,state[key],v=>{state[key]=v;if(key==="kind"){state.design=0;draw()}}));return r};
function draw(){f.textContent="";f.append(sel("Type",all.kinds,"kind"),sel("Layout",all.layouts,"layout"),sel("Size",all.sizes,"size"),sel("Colour",all.hues,"hue"),sel("Tone",["Light","Dark"],"tone"),sel("Decor",all.decos,"deco"));
if(all.designs[state.kind].length>1)f.append(sel("Design",all.designs[state.kind],"design"));
if(state.kind===0)f.append(sel("Name order",["Given first","Family first"],"order"));
for(const[k,l]of FIELDS){if(!WANT[state.kind].split(" ").includes(k))continue;const inp=el("input");inp.placeholder=l;inp.value=state[k]||"";inp.oninput=()=>state[k]=inp.value;f.append(inp)}
const row=el("div",undefined,"row");row.append(btn("Save","go",async()=>{state.look=state.hue*2+state.tone;await api("card",null,form({i,...state}));say("Saved");cards()}),btn("Delete","quiet",async()=>{if(confirm("Delete this card?")){await api("card",null,form({i,del:1}));cards()}}));f.append(row)}
draw();box.append(d)});
if(!list.length)box.append(el("p","No cards yet.","hint"));$("addcard").disabled=list.length>=8;cardTotal=list.length;steps();
const t=$("newkind");if(!t.children.length)all.templates.forEach((x,i)=>{const o=el("option",x.group+": "+x.name);o.value=i;t.append(o)})}
$("addcard").onclick=safe(async()=>{const n=(await api("cards")).cards.length;await api("card",null,form({i:n,template:+$("newkind").value}));await cards()});

const TABS=["Home","Cards","Scripts","Files","Settings"],LABEL={Scripts:"Code"};
function show(name){for(const t of TABS){$("t-"+t).classList.toggle("on",t===name)}for(const b of $("nav").children){b.classList.toggle("on",b.dataset.tab===name);b.setAttribute("aria-selected",b.dataset.tab===name)}
if(name==="Cards")safe(cards)();if(name==="Scripts")safe(scripts)();if(name==="Files")safe(files)();if(name==="Settings"){safe(settings)();safe(nets)()}localStorage.owlyTab=name}
$("nav").setAttribute("role","tablist");for(const t of TABS){const b=el("button",LABEL[t]||t);b.dataset.tab=t;b.setAttribute("role","tab");b.onclick=()=>show(t);$("nav").append(b)}
async function login(){pin=$("pin").value||pin;try{await status()}catch(e){$("why").textContent=e.message;return}
localStorage.owlyPin=pin;$("login").hidden=true;$("app").hidden=false;api("cards").then(a=>{cardTotal=a.cards.length;steps()}).catch(()=>{});
api("time",null,form({t:Math.floor(Date.now()/1000),off:-new Date().getTimezoneOffset()})).catch(()=>{});
const want=new URLSearchParams(location.search).get("tab")||localStorage.owlyTab;show(TABS.includes(want)?want:"Home");setInterval(()=>{if(!document.hidden)status().catch(()=>{})},3000)}
$("open").onclick=login;$("pin").onkeydown=e=>{if(e.key==="Enter")login()};
$("send").onclick=safe(async()=>{await api("message",null,form({title:$("mt").value||"Message",body:$("mb").value}));$("mb").value="";say("Shown on Owly")});

// ---- scripts
const code=$("code");
function lines(){const n=code.value.split("\n").length;$("nums").textContent=Array.from({length:n},(_,i)=>i+1).join("\n");$("nums").scrollTop=code.scrollTop}
function changed(v){dirty=v;$("save").textContent=v?"Save •":"Save"}
const keep=()=>!dirty||confirm("Leave without saving?");
let isApp=false,soon;const kind=()=>isApp?1:0;
// Live: an app is saved and run again a moment after you stop typing.
code.oninput=()=>{lines();changed(true);clearTimeout(soon);if(isApp&&$("live").checked&&$("sname").value.trim())soon=setTimeout(safe(()=>run(true)),900)};code.onscroll=()=>$("nums").scrollTop=code.scrollTop;
code.onkeydown=e=>{const a=code.selectionStart,v=code.value;
if(e.key==="Tab"){e.preventDefault();code.setRangeText("  ",a,code.selectionEnd,"end");code.oninput()}
else if(e.key==="Enter"&&!e.metaKey&&!e.ctrlKey){const line=v.slice(v.lastIndexOf("\n",a-1)+1,a),pad=line.match(/^\s*/)[0]+(/(\bthen|\bdo|\brepeat|\{|function\b.*\))\s*$/.test(line)?"  ":"");
e.preventDefault();code.setRangeText("\n"+pad,a,code.selectionEnd,"end");code.oninput();code.blur();code.focus()}};
document.onkeydown=e=>{if(!(e.metaKey||e.ctrlKey)||!$("t-Scripts").classList.contains("on"))return;
if(e.key==="s"){e.preventDefault();safe(()=>save())()}if(e.key==="Enter"){e.preventDefault();safe(()=>run())()}};
onbeforeunload=e=>{if(dirty)e.preventDefault()};
function put(name,text,app){clearTimeout(soon);open=name;isApp=app;$("livebox").hidden=!app;$("bootbox").hidden=app||!name;$("sname").value=name;code.value=text;lines();changed(false)}
async function load(n,app){put(n,await api("script",{name:n,app:app?1:0}),app);if(!app)$("boot").checked=(await api("startup"))===n}
$("boot").onchange=safe(async()=>{await api("startup",null,form({name:$("boot").checked?open:""}));say($("boot").checked?open+" runs at start":"Nothing runs at start")});
async function scripts(){const box=$("slist"),[apps,list]=await Promise.all([api("scripts",{app:1}),api("scripts")]);box.textContent="";
for(const [title,names,app] of [["Apps, on screen",apps,true],["Scripts",list,false]]){box.append(el("p",title,"hint"));
for(const n of names)box.append(btn(n,n===open&&app===isApp?"on":"",async()=>{if(!keep())return;await load(n,app);scripts()}));
if(!names.length)box.append(el("p","None yet.","hint"))}
if(!open&&!dirty&&apps.length){await load(apps[0],true);box.querySelector("button").className="on"}}
const start=(app,text)=>()=>{if(!keep())return;put("",text,app);changed(true);$("sname").focus()};
$("new").onclick=start(false,'-- Runs on Owly\nowly.show("Hello", "It is " .. owly.time())\n');
$("newapp").onclick=start(true,'-- Change a number or a colour and watch Owly.\nwhile true do\n  owly.cls(0x000000)\n  owly.disc(160, 90, 40, 0x2BE35A)\n  owly.text(160, 170, "Hello!", 0xFFFFFF, 3, true)\n  owly.flip()\nend\n');
async function save(quiet){let n=$("sname").value.trim();if(!n){$("sname").focus();throw new Error("Give it a name")}if(!n.endsWith(".lua"))n+=".lua";
await api("script",{name:n,app:kind()},code.value);const added=open!==n;open=n;$("sname").value=n;changed(false);if(quiet!==true)say("Saved "+n);if(added||quiet!==true)await scripts();return n}
async function run(quiet){const n=await save(quiet);await api("run",null,form({name:n,app:kind()}));$("log").textContent="Running...";clearInterval(watching);
watching=setInterval(async()=>{try{const l=await api("log");$("log").textContent=l.log||(l.running?"Running...":"Done. It printed nothing.");$("log").scrollTop=$("log").scrollHeight;if(!l.running)clearInterval(watching)}catch(e){clearInterval(watching)}},600)}
$("save").onclick=safe(()=>save());$("run").onclick=safe(()=>run());$("stop").onclick=safe(async()=>{await api("stop",null,form());say("Stopped")});
$("del").onclick=safe(async()=>{if(!open)return say("Nothing saved to delete");if(!confirm("Delete "+open+"?"))return;
await api("delete",null,form({path:(isApp?"/owly/apps/":"/owly/scripts/")+open}));say("Deleted "+open);put("","",false);await scripts()});
for(const c of ["show(title, text)","note(text)","wait(ms)","time()","battery()","light(colour, ms)","tone(hz, ms)","buzz(ms)","tilt()","touch()","tapped()","cls(colour)","fill(x,y,w,h,colour,r)","disc(x,y,r,colour)","line(x1,y1,x2,y2,colour,w)","text(x,y,s,colour,size)","flip()","get(url)","post(url, body)","read(path)","write(path, text)","online()","media(key)","clipboard(text)"])$("api").append(el("code","owly."+c));
$("api").append(el("code","print(x)"));

// ---- files
async function send(file,path,name){const d=new FormData();d.append("file",file,name||file.name);const r=await fetch("/api/upload?"+q({path,pin}),{method:"POST",body:d});
if(!r.ok)throw new Error(await r.text())}
async function files(){const list=await api("files",{path:dir}),box=$("files");$("path").textContent=dir;$("up").disabled=dir==="/";box.textContent="";
list.sort((a,b)=>b.dir-a.dir||a.name.localeCompare(b.name));
for(const e of list){const p=join(dir,e.name),row=el("div",undefined,"item"),name=el("span",e.name,"grow cut");
row.append(el("span",e.dir?"DIR":(e.name.split(".").pop()||"").slice(0,3).toUpperCase(),"ico"),name,el("span",e.dir?"":size(e.size),"hint"));
if(e.dir){name.style.cursor="pointer";name.onclick=()=>{dir=p;safe(files)()}}
else{if(isPicture(e.name)&&e.size<700000)row.append(btn("View","quiet",async()=>{peek(p);$("peek").scrollIntoView({behavior:"smooth",block:"center"})}));
const a=el("a","Get","btn");a.href="/api/download?"+q({path:p,pin});a.download=e.name;row.append(a)}
row.append(btn("Rename","quiet",async()=>{const n=prompt("New name",e.name);if(n){await api("rename",null,form({path:p,name:n}));files()}}),
btn("Delete","quiet",async()=>{if(confirm("Delete "+e.name+"?")){await api("delete",null,form({path:p}));files()}}));box.append(row)}
if(!list.length)box.append(el("p","This folder is empty.","hint"))}
$("up").onclick=()=>{dir=dir.replace(/\/[^\/]*$/,"")||"/";safe(files)()};
$("mkdir").onclick=safe(async()=>{const n=prompt("Folder name");if(n){await api("mkdir",null,form({path:join(dir,n)}));files()}});
const upload=safe(async list=>{for(const f of list){say("Uploading "+f.name);await send(f,dir)}say("Uploaded");files()});
$("drop").onclick=()=>$("pick").click();$("pick").onchange=()=>{upload([...$("pick").files]);$("pick").value=""};
$("drop").ondragover=e=>{e.preventDefault();$("drop").classList.add("over")};$("drop").ondragleave=()=>$("drop").classList.remove("over");
$("drop").ondrop=e=>{e.preventDefault();$("drop").classList.remove("over");upload([...e.dataTransfer.files])};
$("addapp").onclick=()=>$("appfile").click();
$("appfile").onchange=safe(async()=>{await api("mkdir",null,form({path:"/owly/apps"})).catch(()=>{});for(const f of $("appfile").files)await send(f,"/owly/apps");$("appfile").value="";say("Added");files()});
const SHOTS="/Pictures/Screenshots",isPicture=n=>/\.(png|jpe?g)$/i.test(n);
function peek(path){const i=$("peek");i.src="/api/download?"+q({path,pin,view:1,t:Date.now()});i.hidden=false}
$("shot").onclick=safe(async()=>{await api("shot",null,"");say("Taking a screenshot");await new Promise(r=>setTimeout(r,1800));dir=SHOTS;await files();
const last=(await api("files",{path:SHOTS})).filter(e=>!e.dir&&isPicture(e.name)).map(e=>e.name).sort().pop();if(last)peek(join(SHOTS,last))});
$("addwall").onclick=()=>$("wall").click();
$("wall").onchange=safe(async()=>{await api("mkdir",null,form({path:"/owly/wallpapers"})).catch(()=>{});
for(const f of $("wall").files){const img=await createImageBitmap(f),c=el("canvas");c.width=320;c.height=240;
const k=Math.max(320/img.width,240/img.height),w=img.width*k,h=img.height*k;c.getContext("2d").drawImage(img,(320-w)/2,(240-h)/2,w,h);
await send(await new Promise(done=>c.toBlob(done,"image/jpeg",0.9)),"/owly/wallpapers",f.name.replace(/\.[^.]*$/,"")+".jpg")}
$("wall").value="";say("Added");files()});

// ---- settings
async function settings(){const s=await api("settings"),box=$("set");box.textContent="";
for(const x of s.fields){const row=el("div",undefined,"item");row.append(el("span",x.label,"grow"));
const set=safe(async v=>{await api("settings",null,form({[x.key]:v}));await settings();await status()});
if(x.options.length<=4){const seg=el("div",undefined,"seg");x.options.forEach((o,i)=>seg.append(btn(o,i==x.value?"on":"",()=>set(i))));row.append(seg)}
else{const sel=el("select");x.options.forEach((o,i)=>{const op=el("option",o);op.value=i;sel.append(op)});sel.value=x.value;sel.onchange=()=>set(sel.value);row.append(sel)}
box.append(row)}}
async function nets(){const list=await api("networks"),box=$("nets");box.textContent="";
for(const n of list){const row=el("div",undefined,"item");row.append(el("span",n,"grow cut"),
btn("New password","quiet",async()=>{$("ssid").value=n;$("pass").value="";$("pass").focus()}),
btn("Forget","quiet",async()=>{if(confirm("Forget "+n+"?")){await api("forget",null,form({ssid:n}));nets()}}));box.append(row)}}
$("wifi").onclick=safe(async()=>{await api("wifi",null,form({ssid:$("ssid").value,pass:$("pass").value}));$("pass").value="";say("Network saved");nets()});
$("flash").onclick=()=>{const f=$("fw").files[0];if(!f)return say("Choose the .bin file first");
const x=new XMLHttpRequest(),d=new FormData(),bar=$("bar");d.append("file",f,f.name);bar.style.display="block";
x.upload.onprogress=e=>bar.firstChild.style.width=Math.round(100*e.loaded/e.total)+"%";
x.onload=()=>say(x.status===200?"Received. Tap Install on Owly.":x.responseText);x.onerror=()=>say("Connection lost. Try again.");
x.open("POST","/api/update?"+q({pin,size:f.size}));x.send(d)};

const hashPin=location.hash.slice(1);if(/^\d{6}$/.test(hashPin)){pin=hashPin;history.replaceState(null,"",location.pathname+location.search)}
if(pin)login();
</script></html>)HTML";
