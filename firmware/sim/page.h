// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The page: the screen, the three circles, the side lights, and a few things that happen to an Owly.
#pragma once
static const char PAGE[] = R"HTML(<!doctype html><meta charset="utf-8"><title>Owly emulator</title><meta name="viewport" content="width=device-width,initial-scale=1">
<style>body{background:#0b0b10;color:#eee;font:15px ui-rounded,system-ui,sans-serif;display:flex;flex-direction:column;align-items:center;gap:18px;padding:24px}
.device{display:flex;align-items:stretch;background:#1c1c24;border:2px solid #3a3a46;border-radius:36px;padding:20px 8px;gap:8px}
.side{display:flex;flex-direction:column;justify-content:space-around;padding:6px 0}.side i{width:14px;height:44px;border-radius:7px;background:#34343f;transition:background .08s,box-shadow .08s}
.face{display:flex;flex-direction:column;align-items:center;gap:14px}canvas{width:min(640px,80vw);aspect-ratio:4/3;border-radius:8px;background:#000;touch-action:none;cursor:pointer}
.circles{display:flex;gap:70px}.circles button{width:34px;height:34px;border-radius:50%;background:none;border:3px solid #66667a;cursor:pointer}
.row{display:flex;flex-wrap:wrap;gap:8px;justify-content:center;max-width:720px}.row button{background:#22222b;color:#eee;border:0;border-radius:18px;padding:9px 16px;cursor:pointer}
.row button:hover{background:#33333f}p{color:#a6a6b4;margin:0;text-align:center;max-width:640px}</style>
<h2>Owly emulator</h2>
<div class="device"><div class="side" id="left"></div><div class="face"><canvas id="screen" width="320" height="240" aria-label="Owly's screen"></canvas>
<div class="circles"><button data-b="0" aria-label="Left circle"></button><button data-b="1" aria-label="Middle circle"></button><button data-b="2" aria-label="Right circle"></button></div></div><div class="side" id="right"></div></div>
<div class="row" id="things"></div>
<p>The screen, the owl and the apps are the firmware's own code, running on this computer. Bluetooth, Wi-Fi, sound and the sensors are not here yet.</p>
<script>
const say=line=>fetch("/console",{method:"POST",headers:{"X-Owly":"1"},body:line});
const c=document.getElementById("screen"),g=c.getContext("2d"),img=g.createImageData(320,240);
for(const id of ["left","right"])document.getElementById(id).innerHTML="<i></i>".repeat(5);
const lamps=[...document.querySelectorAll(".side i")];
async function frame(){try{const b=new Uint8Array(await (await fetch("/frame")).arrayBuffer());
for(let i=0,o=0;i<320*240*2;i+=2,o+=4){const v=b[i]|b[i+1]<<8;img.data[o]=(v>>11)*255/31;img.data[o+1]=(v>>5&63)*255/63;img.data[o+2]=(v&31)*255/31;img.data[o+3]=255}
g.putImageData(img,0,0);lamps.forEach((l,i)=>{const p=320*240*2+(i<5?i:14-i)*3,raw=[b[p],b[p+1],b[p+2]],on=raw.some(v=>v),
// An LED at a tenth of full power already looks bright; a screen needs the number raised to match.
top=Math.max(...raw)||1,lift=255*Math.pow(top/255,.35)/top,[r,gg,bb]=raw.map(v=>Math.round(v*lift)),colour=`rgb(${r},${gg},${bb})`;
l.style.background=on?colour:"#34343f";l.style.boxShadow=on?`0 0 14px 2px ${colour},0 0 36px 6px rgba(${r},${gg},${bb},.45)`:"none"})}catch(e){}
setTimeout(frame,60)}frame();
let from=null;const at=e=>{const r=c.getBoundingClientRect();return[Math.round((e.clientX-r.left)*320/r.width),Math.round((e.clientY-r.top)*240/r.height)]};
c.onpointerdown=e=>{from=[...at(e),Date.now()];c.setPointerCapture(e.pointerId)};
c.onpointerup=e=>{if(!from)return;const[x,y]=at(e),[a,b,t]=from,held=Date.now()-t;from=null;
say(Math.hypot(x-a,y-b)>12?`drag ${a} ${b} ${x} ${y}`:held>500?`press ${a} ${b} ${Math.min(held,3000)}`:`touch ${a} ${b}`)};
document.querySelectorAll(".circles button").forEach(b=>b.onclick=()=>say("tap "+b.dataset.b));
const things=[["Home","page 0"],["Apps","page 1"],["A message",'{"cmd":"note","app":"Mail","title":"Build passed","body":"main is green again."}'],
["An agent needs you",'{"cmd":"ask","id":"a1","agent":"claude","tool":"Bash","hint":"npm test","host":"laptop"}'],
["Music","music Night Drive"],["Music off","music off"],["Shake","owl shake"],["Pick up","owl lift"],["Love","owl 12"],["Sleep","owl 6"],["Night owl","saver 5"]];
for(const[name,line]of things){const b=document.createElement("button");b.textContent=name;b.onclick=()=>say(line);document.getElementById("things").append(b)}
</script>
)HTML";
