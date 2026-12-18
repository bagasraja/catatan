/*
  ESP32 Jam & Cuaca Interaktif (v2)  -  Arduino IDE
  - Waktu dari NTP, cuaca dari Open-Meteo (gratis, tanpa API key)
  - Halaman web dengan animasi langit, matahari/bulan, awan, hujan, petir, kabut
  - Tidak butuh library tambahan untuk mode lokal.
  - MQTT (opsional): kirim data ke broker supaya frontend di GitHub Pages bisa menampilkannya.
    Butuh library "PubSubClient" (Library Manager -> cari PubSubClient, oleh Nick O'Leary).
    Tidak mau pakai MQTT? Ubah "#define USE_MQTT 1" di bawah menjadi 0.
  Serial Monitor: 115200 baud
*/

#include <WiFi.h>
#include <WebServer.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <time.h>
#include "secrets.h"   // salin secrets.example.h -> secrets.h, lalu isi WiFi kamu

// ---- MQTT (opsional) ----
// Butuh library "PubSubClient". Belum dipasang dan tidak mau pakai MQTT? Ubah angka ini jadi 0.
#define USE_MQTT 1
#if USE_MQTT
  #include <PubSubClient.h>
#endif
// Nilai bawaan kalau belum ada di secrets.h (MQTT nonaktif selama topik kosong)
#ifndef SECRET_MQTT_TOPIC
#define SECRET_MQTT_TOPIC ""
#endif
#ifndef SECRET_MQTT_HOST
#define SECRET_MQTT_HOST "broker.emqx.io"
#endif
#ifndef SECRET_MQTT_PORT
#define SECRET_MQTT_PORT 1883
#endif
#ifndef SECRET_FRONTEND_URL
#define SECRET_FRONTEND_URL ""
#endif

// ================== EDIT BAGIAN INI ==================
const char* WIFI_SSID = SECRET_WIFI_SSID;   // diisi di secrets.h
const char* WIFI_PASS = SECRET_WIFI_PASS;   // diisi di secrets.h

// Lokasi (default: Surabaya)
const float LAT = -7.2575f;
const float LON = 112.7521f;

// Zona waktu dalam detik (WIB = UTC+7)
const long GMT_OFFSET_SEC = 7 * 3600;
// =====================================================

const unsigned long WEATHER_INTERVAL = 10UL * 60UL * 1000UL;  // 10 menit
const unsigned long WIFI_TIMEOUT_MS  = 20000UL;

WebServer server(80);

float temperature = 0.0f;
float humidity = 0.0f;
float windSpeed = 0.0f;
int weatherCode = -1;
float radiation = -1;   // W/m2 (-1 = tidak tersedia)
float uvIndex = -1;     // indeks UV (-1 = tidak tersedia)
int cloudCover = -1;    // % awan (-1 = tidak tersedia)
int isDay = -1;         // 1 siang, 0 malam (-1 = tidak tersedia)
bool weatherOk = false;
unsigned long lastWeather = 0;

#if USE_MQTT
WiFiClient mqttNet;
PubSubClient mqtt(mqttNet);
String topicState, topicStatus;
unsigned long lastMqttTry = 0, lastPublish = 0, seenWeather = 0;
#endif
bool mqttOn = false;

// ---------------------- Halaman web ----------------------
const char PAGE[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="id">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<title>Jam Cuaca ESP32</title>
<style>
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
html,body{margin:0;height:100%;overflow:hidden;background:#0b1026;color:#fff;
  font-family:system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;touch-action:manipulation}
#bg{position:fixed;inset:0;width:100%;height:100%}
main{position:relative;z-index:1;height:100%;display:flex;align-items:center;justify-content:center;padding:12px}
.card{position:relative;width:min(94vw,390px);max-height:96vh;overflow:auto;text-align:center;padding:22px 24px 20px;
  border-radius:32px;background:rgba(255,255,255,.13);border:1px solid rgba(255,255,255,.28);
  -webkit-backdrop-filter:blur(18px);backdrop-filter:blur(18px);
  box-shadow:0 20px 60px rgba(0,0,0,.35);text-shadow:0 1px 8px rgba(0,0,0,.25);
  transition:transform .18s ease-out;animation:enter .9s cubic-bezier(.2,.9,.3,1.2) both;scrollbar-width:none}
.card::-webkit-scrollbar{display:none}
@keyframes enter{from{opacity:0;transform:translateY(40px) scale(.92)}to{opacity:1;transform:none}}
#greet{font-size:1rem;opacity:.9;min-height:1.4em}
#gear{position:absolute;top:12px;right:14px;width:38px;height:38px;border:0;border-radius:50%;
  background:rgba(255,255,255,.16);color:#fff;font-size:1.2rem;cursor:pointer;transition:transform .5s,background .2s}
#gear:hover{background:rgba(255,255,255,.3)}
#gear.open{transform:rotate(180deg)}
.ringwrap{position:relative;width:250px;height:250px;margin:6px auto 0}
.ringwrap svg{position:absolute;inset:0;width:100%;height:100%;transform:rotate(-90deg)}
.track{fill:none;stroke:rgba(255,255,255,.16);stroke-width:7}
#ring{fill:none;stroke:url(#grad);stroke-width:7;stroke-linecap:round;stroke-dasharray:741.42;stroke-dashoffset:741.42;
  filter:drop-shadow(0 0 6px rgba(255,255,255,.6))}
.clock{position:absolute;inset:0;display:flex;flex-direction:column;align-items:center;justify-content:center}
#time{display:flex;align-items:flex-start;font-variant-numeric:tabular-nums}
#hm{font-size:3.5rem;font-weight:700;letter-spacing:1px;line-height:1}
#sec{font-size:1.4rem;font-weight:600;margin:4px 0 0 6px;opacity:.85}
.col{font-style:normal;animation:blink 1s steps(2,start) infinite}
@keyframes blink{50%{opacity:.15}}
#ampm{font-size:.85rem;opacity:.8;min-height:1.1em;letter-spacing:2px}
#date{font-size:.88rem;opacity:.85;margin-top:6px;padding:0 24px}
.wx{display:flex;align-items:center;justify-content:center;gap:14px;margin-top:8px}
#icon{font-size:3.4rem;animation:float 3.2s ease-in-out infinite;cursor:pointer;user-select:none}
@keyframes float{50%{transform:translateY(-8px) rotate(4deg)}}
#temp{font-size:2.4rem;font-weight:700;font-variant-numeric:tabular-nums;text-align:left}
#desc{font-size:.95rem;opacity:.9;text-align:left}
.stats{display:flex;gap:10px;margin-top:14px}
.chip{flex:1;display:flex;align-items:center;gap:8px;padding:9px 12px;border-radius:16px;background:rgba(255,255,255,.14);
  font-size:.92rem;position:relative;overflow:hidden}
.chip span{font-size:1.2rem}
.chip small{opacity:.8}
.bar{position:absolute;left:0;bottom:0;height:3px;width:100%;background:rgba(255,255,255,.12)}
.bar i{display:block;height:100%;width:0;background:#7dd3fc;transition:width 1s ease;border-radius:3px}
#fan{display:inline-block;animation:spin 3s linear infinite}
@keyframes spin{to{transform:rotate(360deg)}}
.bright{margin-top:10px;padding:11px 13px;border-radius:16px;background:rgba(255,255,255,.14);text-align:left;
  cursor:pointer;user-select:none;transition:background .2s}
.bright:hover{background:rgba(255,255,255,.2)}
.bh{display:flex;align-items:center;gap:8px;font-size:.95rem}
#bicon{font-size:1.4rem;display:inline-block}
.bh b{flex:1}
.bh small{opacity:.85;font-size:.78rem;font-variant-numeric:tabular-nums}
.bbar{position:relative;height:10px;margin:9px 0 7px;border-radius:10px;background:rgba(0,0,0,.3);overflow:hidden}
#bfill{position:absolute;left:0;top:0;height:100%;width:0;border-radius:10px;
  background-image:linear-gradient(90deg,#1e3a8a 0%,#6366f1 25%,#f59e0b 60%,#fde047 85%,#fffbe0 100%);
  transition:width .9s cubic-bezier(.3,1.2,.5,1),background-size .9s,box-shadow .9s}
.bmeta{display:flex;justify-content:space-between;font-size:.8rem;opacity:.92}
#buv i{font-style:normal;padding:1px 8px;border-radius:999px;margin-left:4px;font-size:.74rem;font-weight:700;color:#1e293b;background:#86efac}
.panel{display:none;margin-top:16px;padding:14px;border-radius:20px;background:rgba(0,0,0,.22);text-align:left}
.panel.open{display:block;animation:pop .3s ease-out}
@keyframes pop{from{opacity:0;transform:translateY(-8px)}to{opacity:1;transform:none}}
.row{display:flex;align-items:center;justify-content:space-between;margin:8px 0;font-size:.88rem}
.seg{display:flex;flex-wrap:wrap;gap:6px}
.seg button{border:0;padding:6px 11px;border-radius:999px;background:rgba(255,255,255,.14);color:#fff;font-size:.82rem;
  cursor:pointer;transition:background .2s,transform .15s}
.seg button:active{transform:scale(.92)}
.seg button.on{background:#fff;color:#1e293b;font-weight:700;text-shadow:none}
input[type=range]{width:100%;accent-color:#fff}
#hint{position:fixed;z-index:2;left:0;right:0;bottom:14px;text-align:center;font-size:.8rem;opacity:.75;
  animation:hintp 2.4s ease-in-out infinite;transition:opacity .6s;pointer-events:none}
@keyframes hintp{50%{opacity:.35}}
@media (max-height:640px){.ringwrap{transform:scale(.8);margin:-16px auto -16px}}
</style>
</head>
<body>
<canvas id="bg"></canvas>
<main>
 <div class="card" id="card">
  <button id="gear" aria-label="Pengaturan">&#9881;</button>
  <div id="greet">Halo!</div>
  <div class="ringwrap">
   <svg viewBox="0 0 260 260">
    <defs><linearGradient id="grad" x1="0" y1="0" x2="1" y2="1">
     <stop offset="0" stop-color="#fde68a"/><stop offset="1" stop-color="#f472b6"/></linearGradient></defs>
    <circle class="track" cx="130" cy="130" r="118"/>
    <circle id="ring" cx="130" cy="130" r="118"/>
   </svg>
   <div class="clock">
    <div id="time"><span id="hm">--:--</span><span id="sec">--</span></div>
    <div id="ampm"></div>
    <div id="date">Menyinkronkan waktu...</div>
   </div>
  </div>
  <div class="wx">
   <div id="icon" title="Ketuk aku!">&#127777;&#65039;</div>
   <div><div id="temp">--</div><div id="desc">Memuat cuaca...</div></div>
  </div>
  <div class="stats">
   <div class="chip"><span>&#128167;</span><div><b id="hum">--</b> <small>lembap</small></div><div class="bar"><i id="humbar"></i></div></div>
   <div class="chip"><span id="fan">&#127744;</span><div><b id="wind">--</b> <small>km/j</small></div></div>
  </div>
  <div class="bright" id="bright" title="Ketuk untuk ganti satuan">
   <div class="bh"><span id="bicon">&#9728;&#65039;</span><b id="blabel">Kecerahan --</b><small id="blux"></small></div>
   <div class="bbar"><i id="bfill"></i></div>
   <div class="bmeta"><span id="buv">UV --</span><span id="bcloud">Awan --</span></div>
  </div>
  <div class="panel" id="panel">
   <div class="row"><span>Suhu</span>
    <div class="seg" data-k="unit"><button data-v="C">&deg;C</button><button data-v="F">&deg;F</button></div></div>
   <div class="row"><span>Format jam</span>
    <div class="seg" data-k="h12"><button data-v="false">24 jam</button><button data-v="true">12 jam</button></div></div>
   <div class="row"><span>Simulasi cuaca</span></div>
   <div class="seg" data-k="sim">
    <button data-v="auto">Otomatis</button><button data-v="clear">Cerah</button><button data-v="cloudy">Berawan</button>
    <button data-v="rain">Hujan</button><button data-v="storm">Badai</button><button data-v="fog">Kabut</button></div>
   <div class="row"><span>Putar waktu</span><b id="hlabel">Otomatis</b></div>
   <input type="range" id="hslider" min="-1" max="23" step="1" value="-1">
  </div>
 </div>
</main>
<div id="hint">Sentuh layar untuk efek &#10024;</div>

<script>
const $=id=>document.getElementById(id);
const pad=n=>String(n).padStart(2,'0');
const rnd=(a,b)=>a+Math.random()*(b-a);
const mix=(a,b,f)=>a.map((v,i)=>v+(b[i]-v)*f);
const rgb=(c,a)=>'rgba('+(c[0]|0)+','+(c[1]|0)+','+(c[2]|0)+','+(a===undefined?1:a)+')';

/* ---------- state & preferensi ---------- */
const S={unit:'C',h12:false,sim:'auto',hour:-1,bu:'lux'};
try{Object.assign(S,JSON.parse(localStorage.getItem('wc2')||'{}'))}catch(e){}
const save=()=>{try{localStorage.setItem('wc2',JSON.stringify(S))}catch(e){}};
let D={ok:false,synced:false,temp:0,hum:0,wind:0,code:-1},base=0,t0=0,have=false;

const DAYS=['Minggu','Senin','Selasa','Rabu','Kamis','Jumat','Sabtu'];
const MONTHS=['Januari','Februari','Maret','April','Mei','Juni','Juli','Agustus','September','Oktober','November','Desember'];
const NAMES={0:'Cerah',1:'Cerah berawan',2:'Berawan sebagian',3:'Mendung',45:'Berkabut',48:'Berkabut tebal',
 51:'Gerimis ringan',53:'Gerimis',55:'Gerimis lebat',61:'Hujan ringan',63:'Hujan sedang',65:'Hujan lebat',
 80:'Hujan lokal',81:'Hujan lokal deras',82:'Hujan sangat deras',95:'Badai petir',96:'Badai petir & es',99:'Badai petir lebat'};
const KN={clear:'Cerah',cloudy:'Berawan',fog:'Berkabut',rain:'Hujan',storm:'Badai petir'};
const KI={clear:['\u2600\uFE0F','\uD83C\uDF19'],cloudy:['\u26C5','\u2601\uFE0F'],fog:['\uD83C\uDF2B\uFE0F','\uD83C\uDF2B\uFE0F'],
 rain:['\uD83C\uDF27\uFE0F','\uD83C\uDF27\uFE0F'],storm:['\u26C8\uFE0F','\u26C8\uFE0F']};

function kindOf(c){
 if(c<=1)return 'clear'; if(c<=3)return 'cloudy'; if(c<=48)return 'fog';
 if(c===82||c>=95)return 'storm'; return 'rain';
}
function effKind(){ if(S.sim!=='auto')return S.sim; return D.ok?kindOf(D.code):'clear'; }
function curSod(){
 if(have)return (base+(performance.now()-t0)/1000)%86400;
 const n=new Date(); return n.getHours()*3600+n.getMinutes()*60+n.getSeconds()+n.getMilliseconds()/1000;
}

/* ---------- ambil data dari ESP32 ---------- */
async function poll(){
 try{
  const d=await (await fetch('/data',{cache:'no-store'})).json();
  D=d;
  if(d.synced){base=d.h*3600+d.mi*60+d.s;t0=performance.now();have=true;}
 }catch(e){}
}
poll();setInterval(poll,5000);

/* ---------- kanvas latar ---------- */
const cv=$('bg'),cx=cv.getContext('2d');
let W=0,H=0,stars=[],clouds=[],drops=[],ripples=[],fx=[],bolt=null,flash=0,cur=null;
let mx=0,my=0,visS=1,fogS=0,rainN=0,dkS=0;
function newDrop(first){return{x:rnd(-60,W+60),y:first?rnd(0,H):rnd(-H*.2,0),l:rnd(10,24),v:rnd(11,20)}}
function init(){
 const dpr=Math.min(window.devicePixelRatio||1,2);
 W=innerWidth;H=innerHeight;
 cv.width=W*dpr;cv.height=H*dpr;cx.setTransform(dpr,0,0,dpr,0,0);
 stars=Array.from({length:100},()=>({x:rnd(0,W),y:rnd(0,H*.7),r:rnd(.4,1.6),p:rnd(0,6.28)}));
 clouds=Array.from({length:9},()=>({x:rnd(-100,W),y:rnd(H*.04,H*.5),s:rnd(.7,1.6),v:rnd(.12,.4),a:0}));
 drops=Array.from({length:260},()=>newDrop(true));
}
addEventListener('resize',init);init();

const SKY=[[0,[8,10,30],[22,28,66]],[5,[18,22,56],[60,50,100]],[6.5,[70,100,170],[255,166,100]],
 [9,[58,141,222],[143,211,255]],[16,[58,141,222],[160,215,255]],[18,[70,60,130],[255,126,95]],
 [19.5,[20,24,60],[60,45,95]],[24,[8,10,30],[22,28,66]]];
const GRAY={clear:[0,1],cloudy:[.3,.95],fog:[.6,1.1],rain:[.6,.75],storm:[.72,.5]};
function skyTarget(h,K){
 let a,b,f=1;
 for(let i=0;i<SKY.length-1;i++){if(h<=SKY[i+1][0]){a=SKY[i];b=SKY[i+1];f=(h-a[0])/(b[0]-a[0]);break;}}
 if(!a){a=SKY[SKY.length-2];b=SKY[SKY.length-1];}
 const g=GRAY[K];
 return [1,2].map(j=>{const c=mix(a[j],b[j],f);const l=(c[0]*.3+c[1]*.59+c[2]*.11)*g[1];return mix(c,[l,l,l],g[0]);});
}
function nightA(h){
 if(h>=19.5||h<5)return 1;
 if(h>=18)return (h-18)/1.5;
 if(h>=5&&h<6.5)return 1-(h-5)/1.5;
 return 0;
}
function drawSun(x,y,t,al){
 const r=46+Math.sin(t/700)*2;
 cx.save();cx.globalAlpha=al;
 let g=cx.createRadialGradient(x,y,r*.5,x,y,r*3.4);
 g.addColorStop(0,'rgba(255,225,130,.6)');g.addColorStop(1,'rgba(255,225,130,0)');
 cx.fillStyle=g;cx.beginPath();cx.arc(x,y,r*3.4,0,6.283);cx.fill();
 cx.strokeStyle='rgba(255,236,160,.55)';cx.lineWidth=3;cx.lineCap='round';
 for(let i=0;i<12;i++){const a=i*Math.PI/6+t/5000;
  cx.beginPath();cx.moveTo(x+Math.cos(a)*r*1.3,y+Math.sin(a)*r*1.3);cx.lineTo(x+Math.cos(a)*r*1.85,y+Math.sin(a)*r*1.85);cx.stroke();}
 g=cx.createRadialGradient(x-r*.3,y-r*.3,r*.1,x,y,r);
 g.addColorStop(0,'#fffbe0');g.addColorStop(1,'#ffc94d');
 cx.fillStyle=g;cx.beginPath();cx.arc(x,y,r,0,6.283);cx.fill();cx.restore();
}
function drawMoon(x,y,t,al){
 const r=38;
 cx.save();cx.globalAlpha=al;
 let g=cx.createRadialGradient(x,y,r*.6,x,y,r*3.2);
 g.addColorStop(0,'rgba(190,210,255,.35)');g.addColorStop(1,'rgba(190,210,255,0)');
 cx.fillStyle=g;cx.beginPath();cx.arc(x,y,r*3.2,0,6.283);cx.fill();
 cx.fillStyle='#eef2ff';cx.beginPath();cx.arc(x,y,r,0,6.283);cx.fill();
 cx.fillStyle='rgba(160,172,210,.45)';
 [[-.3,-.2,.22],[.25,.1,.16],[-.05,.38,.12]].forEach(c=>{cx.beginPath();cx.arc(x+c[0]*r,y+c[1]*r,c[2]*r,0,6.283);cx.fill();});
 cx.restore();
}
function drawCloud(c,col,a,ox){
 const s=c.s*60,X=c.x+ox;
 cx.fillStyle=rgb(col,a);cx.beginPath();
 [[0,0,1],[.9,-.25,.9],[1.8,0,1],[.5,.2,.8],[1.3,.25,.8]].forEach(p=>{
  const px=X+p[0]*s,py=c.y+p[1]*s,r=p[2]*s*.6;cx.moveTo(px+r,py);cx.arc(px,py,r,0,6.283);});
 cx.fill();
}
function strike(x){
 flash=1;const pts=[[x,0]];let px=x,py=0;
 while(py<H*.72){px+=rnd(-45,45);py+=rnd(28,60);pts.push([px,py]);}
 bolt=pts;
}
function burst(x,y){
 const K=effKind(),wet=(K==='rain'||K==='storm');
 ripples.push({x:x,y:y,r:4,a:.7});
 for(let i=0;i<20;i++){const a=rnd(0,6.283),sp=rnd(1,5.5);
  fx.push({x:x,y:y,vx:Math.cos(a)*sp,vy:Math.sin(a)*sp-(wet?2.5:0),g:wet?.16:(K==='clear'?-.025:0),life:1,r:rnd(1.5,3.8),
   c:K==='clear'?[255,226,130]:wet?[190,215,255]:[255,255,255]});}
 if(K==='storm')strike(x);
}

function frame(ts){
 const sod=curSod(),hr=S.hour>=0?S.hour:(sod/3600)%24,K=effKind();
 const tg=skyTarget(hr,K);
 cur=cur?[mix(cur[0],tg[0],.04),mix(cur[1],tg[1],.04)]:tg;
 const g=cx.createLinearGradient(0,0,0,H);g.addColorStop(0,rgb(cur[0]));g.addColorStop(1,rgb(cur[1]));
 cx.fillStyle=g;cx.fillRect(0,0,W,H);

 /* bintang */
 const na=nightA(hr)*(K==='clear'?1:K==='cloudy'?.35:0);
 if(na>.01)stars.forEach(s=>{
  cx.fillStyle='rgba(255,255,255,'+(na*(.5+.5*Math.sin(ts/600+s.p)))+')';
  cx.beginPath();cx.arc(s.x-mx*10,s.y-my*6,s.r,0,6.283);cx.fill();});

 /* matahari & bulan */
 visS+=(({clear:1,cloudy:.55,fog:.2,rain:0,storm:0})[K]-visS)*.05;
 if(visS>.02){
  const sa=Math.min(1,(hr-5.5)*2,(18.5-hr)*2);
  if(sa>0){const p=(hr-6)/12;drawSun(W*(.12+.76*p)-mx*14,H*.5-Math.sin(p*Math.PI)*H*.34,ts,sa*visS);}
  const m=hr<12?hr+24:hr,ma=Math.min(1,(m-17.5)*2,(30.5-m)*2);
  if(ma>0){const p=(m-18)/12;drawMoon(W*(.12+.76*p)-mx*14,H*.5-Math.sin(p*Math.PI)*H*.34,ts,ma*visS);}
 }

 /* awan */
 const CA={clear:0,cloudy:.7,fog:.45,rain:.85,storm:.92}[K];
 dkS+=((({rain:.45,storm:.7})[K]||0)-dkS)*.05;
 const lum=(cur[1][0]+cur[1][1]+cur[1][2])/765;
 let ccol=mix(cur[1],[255,255,255],.25+.45*lum);
 ccol=mix(ccol,[55,62,78],dkS);
 const wspd=D.ok?Math.min(D.wind,40):6;
 clouds.forEach((c,i)=>{
  const t=K==='clear'?(i<3?.22:0):CA;
  c.a+=(t-c.a)*.03;
  c.x+=c.v*(1+wspd/12);
  if(c.x>W+250)c.x=-300;
  if(c.a>.01)drawCloud(c,ccol,c.a,-mx*24*c.s);
 });

 /* kabut */
 fogS+=((({fog:1,rain:.2,storm:.15})[K]||0)-fogS)*.04;
 if(fogS>.01)for(let i=0;i<5;i++){
  const x=((ts*.02*(i%2?1:-1)*(1+i*.2)+i*W/4)%(W+700)+W+700)%(W+700)-350,y=H*(.3+i*.14);
  cx.save();cx.translate(x,y);cx.scale(2.2,.6);
  const fg=cx.createRadialGradient(0,0,0,0,0,300);
  fg.addColorStop(0,'rgba(225,230,238,'+(.4*fogS)+')');fg.addColorStop(1,'rgba(225,230,238,0)');
  cx.fillStyle=fg;cx.beginPath();cx.arc(0,0,300,0,6.283);cx.fill();cx.restore();
 }

 /* hujan */
 const target=K==='storm'?250:K==='rain'?((S.sim==='auto'&&D.ok&&D.code>=51&&D.code<=55)?70:150):0;
 rainN+=(target-rainN)*.05;
 const n=Math.round(rainN),slant=(K==='storm'?6:2)+wspd/40*5,gy=H*.93;
 if(n>1){
  cx.strokeStyle='rgba(200,220,255,.5)';cx.lineWidth=1.3;cx.lineCap='round';cx.beginPath();
  for(let i=0;i<n;i++){const d=drops[i];
   cx.moveTo(d.x,d.y);cx.lineTo(d.x+slant*d.l/18,d.y+d.l);
   d.y+=d.v;d.x+=slant*d.v/18;
   if(d.y>gy){if(Math.random()<.3)ripples.push({x:d.x,y:gy+rnd(0,H*.05),r:1,a:.45});drops[i]=newDrop(false);}}
  cx.stroke();
 }
 for(let i=ripples.length-1;i>=0;i--){const r=ripples[i];
  r.r+=1.1;r.a-=.014;
  if(r.a<=0){ripples.splice(i,1);continue;}
  cx.strokeStyle='rgba(210,225,255,'+r.a+')';cx.lineWidth=1.5;
  cx.beginPath();cx.ellipse(r.x,r.y,r.r,r.r*.35,0,0,6.283);cx.stroke();}

 /* partikel klik */
 for(let i=fx.length-1;i>=0;i--){const p=fx[i];
  p.x+=p.vx;p.y+=p.vy;p.vy+=p.g;p.life-=.02;
  if(p.life<=0){fx.splice(i,1);continue;}
  cx.fillStyle=rgb(p.c,p.life);cx.beginPath();cx.arc(p.x,p.y,p.r*p.life+.4,0,6.283);cx.fill();}

 /* petir */
 if(K==='storm'&&flash<.05&&Math.random()<.006)strike(rnd(W*.1,W*.9));
 if(flash>0){
  if(bolt){cx.save();cx.strokeStyle='rgba(235,240,255,'+flash+')';cx.lineWidth=3;cx.lineJoin='round';
   cx.shadowColor='#bcd4ff';cx.shadowBlur=22;cx.beginPath();
   bolt.forEach((p,i)=>i?cx.lineTo(p[0],p[1]):cx.moveTo(p[0],p[1]));cx.stroke();cx.restore();}
  cx.fillStyle='rgba(255,255,255,'+(flash*.32)+')';cx.fillRect(0,0,W,H);
  flash-=.045;if(flash<=0)bolt=null;
 }

 ui(sod,hr,K);
 requestAnimationFrame(frame);
}

/* ---------- UI kartu ---------- */
const CIRC=741.42,ring=$('ring');
let lastHM='',lastDate='',lastDesc='',lastIcon='',lastGreet='',tShow=0;
function ui(sod,hr,K){
 let h=Math.floor(sod/3600)%24;const m=Math.floor(sod/60)%60,s=Math.floor(sod)%60;let ap='';
 if(S.h12){ap=h>=12?'PM':'AM';h=h%12||12;}
 const hm=have?pad(h)+'<i class="col">:</i>'+pad(m):'--<i class="col">:</i>--';
 if(hm!==lastHM){$('hm').innerHTML=hm;lastHM=hm;}
 $('sec').textContent=have?pad(s):'--';
 $('ampm').textContent=have?ap:'';
 ring.style.strokeDashoffset=CIRC*(1-(sod%60)/60);

 const ds=D.synced?DAYS[D.wd]+', '+D.d+' '+MONTHS[D.mo]+' '+D.y:'Menyinkronkan waktu...';
 if(ds!==lastDate){$('date').textContent=ds;lastDate=ds;}

 const night=hr<5.5||hr>=19;
 const gr=hr<4?'Selamat dini hari':hr<11?'Selamat pagi':hr<15?'Selamat siang':hr<18?'Selamat sore':'Selamat malam';
 if(gr!==lastGreet){$('greet').textContent=gr+' \uD83D\uDC4B';lastGreet=gr;}

 const icon=KI[K][night?1:0];
 if(icon!==lastIcon){$('icon').textContent=icon;lastIcon=icon;}
 let desc=S.sim!=='auto'?KN[K]+' (simulasi)':(D.ok?(NAMES[D.code]||KN[K]):'Memuat cuaca...');
 if(desc!==lastDesc){$('desc').textContent=desc;lastDesc=desc;}

 if(D.ok){
  const tv=S.unit==='F'?D.temp*9/5+32:D.temp;
  tShow+=(tv-tShow)*.1;if(Math.abs(tv-tShow)<.05)tShow=tv;
  $('temp').textContent=tShow.toFixed(1)+'\u00B0'+S.unit;
  $('hum').textContent=Math.round(D.hum)+'%';$('humbar').style.width=D.hum+'%';
  $('wind').textContent=D.wind.toFixed(1);
  $('fan').style.animationDuration=Math.max(.4,6-D.wind/6)+'s';
 }
 bright(hr,K);
}

/* ---------- kecerahan hari ---------- */
let lastB='';
function bLabel(r,day){
 if(!day||r<5)return 'Gelap';
 if(r<80)return 'Redup';
 if(r<250)return 'Cukup terang';
 if(r<500)return 'Terang';
 if(r<800)return 'Sangat terang';
 return 'Terik';
}
const BICON={'Gelap':'\uD83C\uDF19','Redup':'\uD83C\uDF25\uFE0F','Cukup terang':'\u26C5','Terang':'\uD83C\uDF24\uFE0F','Sangat terang':'\u2600\uFE0F','Terik':'\u2600\uFE0F'};
function uvInfo(u){
 return u<3?['Rendah','#86efac']:u<6?['Sedang','#fde047']:u<8?['Tinggi','#fdba74']:u<11?['Sangat tinggi','#fca5a5']:['Ekstrem','#d8b4fe'];
}
function luxText(r){const v=r*110;return (v<1000?Math.round(v/10)*10:Math.round(v/100)*100).toLocaleString('id-ID')+' lux';}
function bright(hr,K){
 const sim=S.sim!=='auto'||S.hour>=0,haveRad=!sim&&D.ok&&D.rad>=0,haveCloud=!sim&&D.ok&&D.cloud>=0;
 const sf=hr>=6&&hr<=18?Math.sin(Math.PI*(hr-6)/12):0;
 let rad,uv,cl,day;
 if(haveRad){
  rad=D.rad;uv=D.uv>=0?D.uv:rad/90;cl=haveCloud?D.cloud:null;day=D.day>=0?D.day===1:sf>0;
 }else{
  const cf=haveCloud?1-.75*Math.pow(D.cloud/100,3.4):({clear:1,cloudy:.55,fog:.35,rain:.25,storm:.12})[K];
  rad=1000*sf*cf;uv=11*sf*cf;
  cl=haveCloud?D.cloud:({clear:10,cloudy:60,fog:90,rain:85,storm:95})[K];day=sf>0;
 }
 const pct=Math.round(Math.min(1,rad/1000)*100),lab=bLabel(rad,day);
 const tag=sim?' (simulasi)':haveRad?'':' (estimasi)';
 const val=S.bu==='w'?Math.round(rad)+' W/m\u00B2':luxText(rad);
 const ui2=uvInfo(uv);
 const key=[pct,lab,tag,val,uv.toFixed(1),cl===null?'-':Math.round(cl)].join('|');
 if(key===lastB)return;lastB=key;
 $('blabel').textContent=lab+tag;$('bicon').textContent=BICON[lab];$('blux').textContent=val;
 const f=$('bfill');
 f.style.width=pct+'%';f.style.backgroundSize=(10000/Math.max(pct,4))+'% 100%';
 f.style.boxShadow='0 0 '+(pct/5)+'px rgba(253,224,71,'+(pct/100)+')';
 $('buv').innerHTML='UV '+uv.toFixed(1)+' <i style="background:'+ui2[1]+'">'+ui2[0]+'</i>';
 $('bcloud').textContent=cl===null?'':'Awan '+Math.round(cl)+'%';
}

/* ---------- interaksi ---------- */
const card=$('card'),panel=$('panel');
$('bright').onclick=()=>{S.bu=S.bu==='w'?'lux':'w';save();lastB='';};
$('gear').onclick=()=>{panel.classList.toggle('open');$('gear').classList.toggle('open');};
function seg(){
 document.querySelectorAll('.seg').forEach(sg=>{const k=sg.dataset.k;
  sg.querySelectorAll('button').forEach(b=>b.classList.toggle('on',String(S[k])===b.dataset.v));});
}
document.querySelectorAll('.seg').forEach(sg=>sg.addEventListener('click',e=>{
 const b=e.target.closest('button');if(!b)return;
 const k=sg.dataset.k,v=b.dataset.v;
 S[k]=k==='h12'?v==='true':v;save();seg();
}));
const sl=$('hslider');
function hlab(){sl.value=S.hour;$('hlabel').textContent=S.hour<0?'Otomatis':pad(S.hour)+':00';}
sl.oninput=()=>{S.hour=+sl.value;hlab();save();};
$('icon').onclick=e=>{e.stopPropagation();const r=e.target.getBoundingClientRect();burst(r.left+r.width/2,r.top+r.height/2);};
function hideHint(){$('hint').style.opacity=0;}
document.addEventListener('pointerdown',e=>{
 if(e.target.closest('button,input,.panel,.bright'))return;
 burst(e.clientX,e.clientY);hideHint();
});
document.addEventListener('pointermove',e=>{
 mx=e.clientX/W-.5;my=e.clientY/H-.5;
 card.style.transform='perspective(900px) rotateX('+(-my*7).toFixed(2)+'deg) rotateY('+(mx*9).toFixed(2)+'deg)';
});
document.addEventListener('pointerleave',()=>{card.style.transform='';mx=my=0;});
seg();hlab();
requestAnimationFrame(frame);
</script>
</body>
</html>
)rawliteral";

// ---------------------- Fungsi bantu ----------------------
// Ambil angka dari blok "current":{...} pada balasan Open-Meteo
String jsonValue(const String& json, const String& key) {
  int start = json.indexOf("\"current\":{");
  if (start < 0) return "";
  String k = "\"" + key + "\":";
  int i = json.indexOf(k, start);
  if (i < 0) return "";
  i += k.length();
  int endComma = json.indexOf(',', i);
  int endBrace = json.indexOf('}', i);
  int end = endComma;
  if (end < 0 || (endBrace >= 0 && endBrace < end)) end = endBrace;
  if (end < 0) return "";
  return json.substring(i, end);
}

bool connectWiFi() {
  Serial.printf("Menyambung ke \"%s\"", WIFI_SSID);
  WiFi.disconnect(true);
  delay(200);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  unsigned long startMs = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - startMs < WIFI_TIMEOUT_MS) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("Tersambung! Buka di browser: http://");
    Serial.println(WiFi.localIP());
    return true;
  }
  Serial.println("Gagal tersambung ke WiFi.");
  return false;
}

float numOr(const String& v, float def) {
  if (v.length() == 0 || v == "null") return def;
  return v.toFloat();
}

// Satu permintaan ke Open-Meteo dengan daftar variabel tertentu. true = berhasil.
bool requestWeather(const String& vars) {
  WiFiClientSecure client;
  client.setInsecure();  // lewati verifikasi sertifikat (aman untuk data cuaca publik)
  HTTPClient http;

  String url = "https://api.open-meteo.com/v1/forecast?latitude=" + String(LAT, 4) +
               "&longitude=" + String(LON, 4) + "&current=" + vars;

  if (!http.begin(client, url)) {
    Serial.println("Cuaca: gagal memulai request");
    return false;
  }
  int code = http.GET();
  if (code != 200) {
    Serial.printf("Cuaca: HTTP error %d\n", code);
    http.end();
    return false;
  }
  String body = http.getString();
  http.end();

  String t = jsonValue(body, "temperature_2m");
  String c = jsonValue(body, "weather_code");
  if (!t.length() || !c.length()) {
    Serial.println("Cuaca: gagal membaca balasan");
    return false;
  }
  temperature = t.toFloat();
  humidity = numOr(jsonValue(body, "relative_humidity_2m"), 0);
  windSpeed = numOr(jsonValue(body, "wind_speed_10m"), 0);
  weatherCode = c.toInt();
  radiation = numOr(jsonValue(body, "shortwave_radiation"), -1);
  uvIndex = numOr(jsonValue(body, "uv_index"), -1);
  cloudCover = (int)numOr(jsonValue(body, "cloud_cover"), -1);
  isDay = (int)numOr(jsonValue(body, "is_day"), -1);
  weatherOk = true;

  Serial.printf("Cuaca: %.1f C, lembap %.0f%%, angin %.1f km/j, kode %d\n",
                temperature, humidity, windSpeed, weatherCode);
  Serial.printf("Kecerahan: radiasi %.0f W/m2, UV %.1f, awan %d%%, siang=%d\n",
                radiation, uvIndex, cloudCover, isDay);
  return true;
}

void fetchWeather() {
  lastWeather = millis();
  if (WiFi.status() != WL_CONNECTED) return;

  const String base = "temperature_2m,relative_humidity_2m,weather_code,wind_speed_10m,is_day,cloud_cover";
  // Coba lengkap dulu (radiasi matahari + UV). Kalau API menolak, ulangi tanpa keduanya;
  // halaman web lalu memperkirakan kecerahan dari tutupan awan.
  if (!requestWeather(base + ",uv_index,shortwave_radiation")) {
    Serial.println("Mencoba ulang tanpa data kecerahan...");
    requestWeather(base);
  }
}

// Bagian JSON cuaca yang dipakai bersama oleh /data dan MQTT
String weatherFields() {
  String j = "\"ok\":" + String(weatherOk ? "true" : "false");
  j += ",\"temp\":" + String(temperature, 1);
  j += ",\"hum\":" + String((int)humidity);
  j += ",\"wind\":" + String(windSpeed, 1);
  j += ",\"code\":" + String(weatherCode);
  j += ",\"rad\":" + String(radiation, 0);
  j += ",\"uv\":" + String(uvIndex, 1);
  j += ",\"cloud\":" + String(cloudCover);
  j += ",\"day\":" + String(isDay);
  return j;
}

// ---------------------- MQTT ----------------------
// Topik:  <TOPIK>/state   (retained)  data cuaca + zona waktu, tiap 30 detik
//         <TOPIK>/status  (retained)  "online" / "offline" (otomatis lewat Last Will)
#if USE_MQTT
void publishState() {
  if (!mqtt.connected()) return;
  time_t now = time(nullptr);
  String json = "{\"tz\":" + String(GMT_OFFSET_SEC);
  json += ",\"ts\":" + String(now > 1700000000 ? (unsigned long)now : 0UL);
  json += "," + weatherFields() + "}";
  bool ok = mqtt.publish(topicState.c_str(), json.c_str(), true);  // true = retained
  lastPublish = millis();
  Serial.printf("MQTT publish %s (%u byte)\n", ok ? "OK" : "GAGAL", (unsigned)json.length());
}

bool mqttConnect() {
  String cid = "esp32-weather-" + String((uint32_t)(ESP.getEfuseMac() & 0xFFFFFF), HEX);
  Serial.printf("MQTT: menyambung ke %s:%d ... ", SECRET_MQTT_HOST, (int)SECRET_MQTT_PORT);
  // Last Will: kalau ESP32 putus mendadak, broker otomatis menandai "offline"
  if (mqtt.connect(cid.c_str(), nullptr, nullptr, topicStatus.c_str(), 1, true, "offline")) {
    Serial.println("tersambung");
    mqtt.publish(topicStatus.c_str(), "online", true);
    publishState();
    return true;
  }
  Serial.printf("gagal (rc=%d)\n", mqtt.state());
  return false;
}

void mqttSetup() {
  if (strlen(SECRET_MQTT_TOPIC) == 0) {
    Serial.println("MQTT: nonaktif (SECRET_MQTT_TOPIC kosong). Halaman lokal tetap jalan.");
    return;
  }
  topicState = String(SECRET_MQTT_TOPIC) + "/state";
  topicStatus = String(SECRET_MQTT_TOPIC) + "/status";
  mqtt.setServer(SECRET_MQTT_HOST, SECRET_MQTT_PORT);
  mqtt.setBufferSize(512);   // bawaan 256 byte, terlalu kecil untuk JSON ini
  mqtt.setSocketTimeout(4);  // supaya web server tidak macet lama kalau broker susah dihubungi
  mqttOn = true;
  if (strlen(SECRET_FRONTEND_URL) > 0) {
    Serial.printf("Frontend GitHub: %s?t=%s\n", SECRET_FRONTEND_URL, SECRET_MQTT_TOPIC);
  } else {
    Serial.printf("Topik MQTT: %s/state  (buka frontend dengan ?t=%s)\n", SECRET_MQTT_TOPIC, SECRET_MQTT_TOPIC);
  }
}

void mqttLoop() {
  if (!mqttOn) return;
  if (!mqtt.connected()) {
    if (lastMqttTry == 0 || millis() - lastMqttTry > 15000) {
      lastMqttTry = millis();
      mqttConnect();
    }
    return;
  }
  mqtt.loop();
  if (lastWeather != seenWeather) {          // ada data cuaca baru -> kirim segera
    seenWeather = lastWeather;
    publishState();
  } else if (millis() - lastPublish > 30000) {  // detak jantung tiap 30 detik
    publishState();
  }
}
#else
void mqttSetup() {
  if (strlen(SECRET_MQTT_TOPIC) > 0) Serial.println("MQTT: dimatikan (USE_MQTT = 0 di sketch).");
}
void mqttLoop() {}
#endif

// ---------------------- Handler web ----------------------
void handleRoot() {
  server.send_P(200, "text/html", PAGE);
}

void handleData() {
  struct tm t;
  bool synced = getLocalTime(&t, 10);

  String json = "{\"synced\":" + String(synced ? "true" : "false");
  if (synced) {
    json += ",\"h\":" + String(t.tm_hour);
    json += ",\"mi\":" + String(t.tm_min);
    json += ",\"s\":" + String(t.tm_sec);
    json += ",\"y\":" + String(t.tm_year + 1900);
    json += ",\"mo\":" + String(t.tm_mon);
    json += ",\"d\":" + String(t.tm_mday);
    json += ",\"wd\":" + String(t.tm_wday);
  }
  json += "," + weatherFields() + "}";

  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", json);
}

// ---------------------- Arduino ----------------------
void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\n=== ESP32 Jam & Cuaca Interaktif v2 ===");

  while (!connectWiFi()) {
    Serial.println("Coba lagi 5 detik... (cek SSID/password, hanya WiFi 2.4 GHz)");
    delay(5000);
  }

  configTime(GMT_OFFSET_SEC, 0, "pool.ntp.org", "time.google.com");
  fetchWeather();

  server.on("/", handleRoot);
  server.on("/data", handleData);
  server.begin();
  Serial.println("Web server berjalan.");
  mqttSetup();
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi terputus, menyambung ulang...");
    connectWiFi();
  }

  server.handleClient();

  if (millis() - lastWeather > WEATHER_INTERVAL) {
    fetchWeather();
  }

  mqttLoop();
}
