// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The page: Owly in three dimensions (M5Stack's case, see case-LICENSE.txt) with the live screen and side lights,
// or flat where there is no WebGL, and a few things that happen to an Owly.
#pragma once
static const char PAGE[] = R"HTML(<!doctype html><meta charset="utf-8"><title>Owly emulator</title><meta name="viewport" content="width=device-width,initial-scale=1">
<style>body{background:#0b0b10;color:#eee;font:15px ui-rounded,system-ui,sans-serif;display:flex;flex-direction:column;align-items:center;gap:18px;padding:24px}
#three{width:min(720px,94vw);aspect-ratio:4/3;background:none;touch-action:none;cursor:grab}
.device{display:none;align-items:stretch;background:#1c1c24;border:2px solid #3a3a46;border-radius:36px;padding:20px 8px;gap:8px}
.side{display:flex;flex-direction:column;justify-content:space-around;padding:6px 0}.side i{width:14px;height:44px;border-radius:7px;background:#34343f;transition:background .08s,box-shadow .08s}
.face{display:flex;flex-direction:column;align-items:center;gap:14px}canvas{width:min(640px,80vw);aspect-ratio:4/3;border-radius:8px;background:#000;touch-action:none;cursor:pointer}
.circles{display:flex;gap:70px}.circles button{width:34px;height:34px;border-radius:50%;background:none;border:3px solid #66667a;cursor:pointer}
.row{display:flex;flex-wrap:wrap;gap:8px;justify-content:center;max-width:720px}.row button{background:#22222b;color:#eee;border:0;border-radius:18px;padding:9px 16px;cursor:pointer}
.row button:hover{background:#33333f}p{color:#a6a6b4;margin:0;text-align:center;max-width:640px}</style>
<h2>Owly emulator</h2>
<canvas id="three" aria-label="Owly, to turn and to touch"></canvas>
<div class="device"><div class="side" id="left"></div><div class="face"><canvas id="screen" width="320" height="240" aria-label="Owly's screen"></canvas>
<div class="circles"><button data-b="0" aria-label="Left circle"></button><button data-b="1" aria-label="Middle circle"></button><button data-b="2" aria-label="Right circle"></button></div></div><div class="side" id="right"></div></div>
<div class="row" id="things"></div>
<p>The screen, the owl and the apps are the firmware's own code, running on this computer. Drag beside the screen to turn it. Bluetooth, Wi-Fi, sound and the sensors are not here yet.</p>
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
l.style.background=on?colour:"#34343f";l.style.boxShadow=on?`0 0 14px 2px ${colour},0 0 36px 6px rgba(${r},${gg},${bb},.45)`:"none";shine[i]=on?[r/255,gg/255,bb/255]:[.2,.2,.24]});if(draw)draw()}catch(e){}
setTimeout(frame,60)}
const shine=Array.from({length:10},()=>[.2,.2,.24]);let draw=null;
let from=null;const at=e=>{const r=c.getBoundingClientRect();return[Math.round((e.clientX-r.left)*320/r.width),Math.round((e.clientY-r.top)*240/r.height)]};
c.onpointerdown=e=>{from=[...at(e),Date.now()];c.setPointerCapture(e.pointerId)};
c.onpointerup=e=>{if(!from)return;const[x,y]=at(e),[a,b,t]=from,held=Date.now()-t;from=null;
say(Math.hypot(x-a,y-b)>12?`drag ${a} ${b} ${x} ${y}`:held>500?`press ${a} ${b} ${Math.min(held,3000)}`:`touch ${a} ${b}`)};
document.querySelectorAll(".circles button").forEach(b=>b.onclick=()=>say("tap "+b.dataset.b));
const things=[["Home","page 0"],["Apps","page 1"],["A message",'{"cmd":"note","app":"Mail","title":"Build passed","body":"main is green again."}'],
["An agent needs you",'{"cmd":"ask","id":"a1","agent":"claude","tool":"Bash","hint":"npm test","host":"laptop"}'],
["Music","music Night Drive"],["Music off","music off"],["Shake","owl shake"],["Pick up","owl lift"],["Love","owl 12"],["Sleep","owl 6"],["Night owl","saver 5"]];
for(const[name,line]of things){const b=document.createElement("button");b.textContent=name;b.onclick=()=>say(line);document.getElementById("things").append(b)}

// ---- the device itself, in millimetres: x right, y up, z towards you
const view=document.getElementById("three"),gl=view.getContext("webgl",{antialias:true});
const FRONT=11.75,HALF=26.4,SCREEN={x:-20.1,y:19.1,w:40.2,h:30.2},CIRCLES=[-11.06,0,11.06],CIRCLE_Y=-17.6,FAR=260,LENS=4.3;
let yaw=-0.45,pitch=0.14;
async function build(){
const shader=(kind,text)=>{const s=gl.createShader(kind);gl.shaderSource(s,text);gl.compileShader(s);return s};
const program=gl.createProgram();
gl.attachShader(program,shader(gl.VERTEX_SHADER,`attribute vec3 p,n;attribute vec2 uv;uniform mat3 turn;uniform float aspect;varying vec3 nn;varying vec2 t;
void main(){vec3 q=turn*p;float w=(${FAR}.0-q.z)/${FAR}.0;gl_Position=vec4(q.x*${LENS/150}/aspect,q.y*${LENS/150},-q.z/200.0*w,w);nn=turn*n;t=uv;}`));
gl.attachShader(program,shader(gl.FRAGMENT_SHADER,`precision mediump float;uniform int mode;uniform vec3 colour;uniform sampler2D screen;varying vec3 nn;varying vec2 t;
void main(){if(mode==2){gl_FragColor=texture2D(screen,t);return;}vec3 c=colour;if(mode==0){vec3 n=normalize(nn);if(n.z<0.0)n=-n;
float key=clamp(dot(n,vec3(-0.45,0.62,0.64)),0.0,1.0),fill=clamp(dot(n,vec3(0.75,-0.1,0.65)),0.0,1.0);c=colour*(0.22+0.66*key+0.2*fill)+pow(key,18.0)*0.27;}gl_FragColor=vec4(c,1.0);}`));
gl.linkProgram(program);gl.useProgram(program);
const at=name=>gl.getAttribLocation(program,name),uni=name=>gl.getUniformLocation(program,name);
const turnAt=uni("turn"),aspectAt=uni("aspect"),modeAt=uni("mode"),colourAt=uni("colour");
function mesh(points,uvs){ // triangles, nine numbers each, with a flat normal worked out for every one
 const data=new Float32Array(points.length/3*8);
 for(let i=0,v=0;i<points.length;i+=9){const a=points.slice(i,i+3),b=points.slice(i+3,i+6),d=points.slice(i+6,i+9);
  const e=[b[0]-a[0],b[1]-a[1],b[2]-a[2]],f=[d[0]-a[0],d[1]-a[1],d[2]-a[2]];
  const n=[e[1]*f[2]-e[2]*f[1],e[2]*f[0]-e[0]*f[2],e[0]*f[1]-e[1]*f[0]],l=Math.hypot(...n)||1;
  for(let k=0;k<3;k++,v++)data.set([points[i+k*3],points[i+k*3+1],points[i+k*3+2],n[0]/l,n[1]/l,n[2]/l,...(uvs?uvs.slice(v*2,v*2+2):[0,0])],v*8)}
 const buffer=gl.createBuffer();gl.bindBuffer(gl.ARRAY_BUFFER,buffer);gl.bufferData(gl.ARRAY_BUFFER,data,gl.STATIC_DRAW);
 return{buffer,count:points.length/3}}
function show(m,mode,colour){gl.bindBuffer(gl.ARRAY_BUFFER,m.buffer);
 for(const[name,size,offset]of[["p",3,0],["n",3,12],["uv",2,24]]){gl.enableVertexAttribArray(at(name));gl.vertexAttribPointer(at(name),size,gl.FLOAT,false,32,offset)}
 gl.uniform1i(modeAt,mode);if(colour)gl.uniform3fv(colourAt,colour);gl.drawArrays(gl.TRIANGLES,0,m.count)}
const quad=(x0,y0,x1,y1,z)=>[x0,y0,z,x1,y0,z,x1,y1,z,x0,y0,z,x1,y1,z,x0,y1,z];
const round=(cx,cy,w,h,r,z)=>{const rim=[];for(const[sx,sy,from]of[[1,1,0],[-1,1,1],[-1,-1,2],[1,-1,3]])for(let i=0;i<=8;i++){const a=(from+i/8)*Math.PI/2;
 rim.push([cx+sx*(w/2-r)+Math.cos(a)*r,cy+sy*(h/2-r)+Math.sin(a)*r])}
 return rim.flatMap((p,i)=>{const q=rim[(i+1)%rim.length];return[cx,cy,z,p[0],p[1],z,q[0],q[1],z]})};
const shell=mesh(Float32Array.from(new Int16Array(await (await fetch("/case")).arrayBuffer()),v=>v/100));
const glass=mesh(round(0,0,HALF*2,HALF*2,6.5,FRONT+.3));
const face=mesh(quad(SCREEN.x,SCREEN.y-SCREEN.h,SCREEN.x+SCREEN.w,SCREEN.y,FRONT+1.2),[0,1,1,1,1,0,0,1,1,0,0,0]);
const rings=CIRCLES.flatMap(x=>[mesh(round(x,CIRCLE_Y,2.9,2.9,1.45,FRONT+1.2)),mesh(round(x,CIRCLE_Y,2.4,2.4,1.2,FRONT+1.5))]);
const strips=[];for(const side of[-1,1])for(let i=0;i<5;i++){const x=side*26.6,a=18.6-i*7.44,b=a-7.44;strips.push(mesh([x,a,-7.1,x,b,-7.1,x,b,-3.4,x,a,-7.1,x,b,-3.4,x,a,-3.4]))}
gl.bindTexture(gl.TEXTURE_2D,gl.createTexture());
for(const[k,v]of[[gl.TEXTURE_MIN_FILTER,gl.LINEAR],[gl.TEXTURE_MAG_FILTER,gl.LINEAR],[gl.TEXTURE_WRAP_S,gl.CLAMP_TO_EDGE],[gl.TEXTURE_WRAP_T,gl.CLAMP_TO_EDGE]])gl.texParameteri(gl.TEXTURE_2D,k,v);
draw=()=>{const w=Math.round(view.clientWidth*devicePixelRatio),h=Math.round(view.clientHeight*devicePixelRatio);
 if(view.width!==w||view.height!==h){view.width=w;view.height=h}
 gl.viewport(0,0,w,h);gl.clearColor(0,0,0,0);gl.clear(gl.COLOR_BUFFER_BIT|gl.DEPTH_BUFFER_BIT);gl.enable(gl.DEPTH_TEST);
 const m=turn();gl.uniformMatrix3fv(turnAt,false,[m[0],m[3],m[6],m[1],m[4],m[7],m[2],m[5],m[8]]);gl.uniform1f(aspectAt,w/h);
 show(shell,0,[.93,.64,.14]);strips.forEach((s,i)=>show(s,1,shine[i]));show(glass,1,[.035,.035,.047]);
 rings.forEach((r,i)=>show(r,1,i%2?[.035,.035,.047]:[.25,.25,.3]));gl.texImage2D(gl.TEXTURE_2D,0,gl.RGB,gl.RGB,gl.UNSIGNED_BYTE,c);show(face,2)};
draw()}
// row by row: pitch after yaw
function turn(){const cy=Math.cos(yaw),sy=Math.sin(yaw),cx=Math.cos(pitch),sx=Math.sin(pitch);return[cy,0,sy,sx*sy,cx,-sx*cy,-cx*sy,sx,cx*cy]}
// Where on the front a pointer is, in millimetres, or null when the front is turned away.
function onFront(e){const r=view.getBoundingClientRect(),m=turn(),nx=((e.clientX-r.left)/r.width*2-1)*r.width/r.height,ny=1-(e.clientY-r.top)/r.height*2;
 const back=v=>[m[0]*v[0]+m[3]*v[1]+m[6]*v[2],m[1]*v[0]+m[4]*v[1]+m[7]*v[2],m[2]*v[0]+m[5]*v[1]+m[8]*v[2]];
 const eye=back([0,0,FAR]),ray=back([nx*150/LENS,ny*150/LENS,-FAR]);
 if(ray[2]>=0||eye[2]<FRONT)return null;
 const k=(FRONT-eye[2])/ray[2],x=eye[0]+ray[0]*k,y=eye[1]+ray[1]*k;
 return Math.abs(x)<HALF&&Math.abs(y)<HALF?[x,y]:null}
const pixel=p=>[Math.round(Math.min(319,Math.max(0,(p[0]-SCREEN.x)/SCREEN.w*320))),Math.round(Math.min(239,Math.max(0,(SCREEN.y-p[1])/SCREEN.h*240)))];
let held=null,turning=null,last=null;
view.onpointerdown=e=>{view.setPointerCapture(e.pointerId);const p=onFront(e);
 const circle=p?CIRCLES.findIndex(x=>Math.hypot(p[0]-x,p[1]-CIRCLE_Y)<3.5):-1;
 if(circle>=0){say("tap "+circle);return}
 if(p&&p[0]>SCREEN.x&&p[0]<SCREEN.x+SCREEN.w&&p[1]<SCREEN.y&&p[1]>SCREEN.y-SCREEN.h){held=[...pixel(p),Date.now()];last=held}else turning=[e.clientX,e.clientY]};
view.onpointermove=e=>{if(turning){yaw+=(e.clientX-turning[0])*.008;pitch=Math.min(1.4,Math.max(-1.4,pitch+(e.clientY-turning[1])*.008));turning=[e.clientX,e.clientY];if(draw)draw()}
 else if(held){const p=onFront(e);if(p)last=pixel(p)}};
view.onpointerup=e=>{turning=null;if(!held)return;const p=onFront(e),[x,y]=p?pixel(p):last,[a,b,t]=held,ms=Date.now()-t;held=null;
 say(Math.hypot(x-a,y-b)>12?`drag ${a} ${b} ${x} ${y}`:ms>500?`press ${a} ${b} ${Math.min(ms,3000)}`:`touch ${a} ${b}`)};
view.ondblclick=e=>{if(!onFront(e)){yaw=-0.45;pitch=0.14;if(draw)draw()}};
if(gl)build();else{view.remove();document.querySelector(".device").style.display="flex"}
frame();
</script>
)HTML";
