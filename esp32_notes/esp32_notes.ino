/*
  ESP32 Catatan & To-Do (self-hosted)  -  Arduino IDE
  - Daftar tugas + catatan bebas, disimpan di flash ESP32 (LittleFS)
  - Tetap ada setelah ESP32 mati / restart
  - Bisa dibuka dari banyak perangkat sekaligus (sinkron otomatis)
  - Tanpa library tambahan
  Serial Monitor: 115200 baud
*/

#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <LittleFS.h>
#include "secrets.h"   // salin secrets.example.h -> secrets.h, lalu isi WiFi kamu

// ================== EDIT BAGIAN INI ==================
const char* WIFI_SSID = SECRET_WIFI_SSID;   // diisi di secrets.h
const char* WIFI_PASS = SECRET_WIFI_PASS;   // diisi di secrets.h

// PIN akses (opsional). Kosongkan "" kalau tidak mau pakai PIN.
// Sangat disarankan diisi kalau halaman ini dibuka lewat Cloudflare Tunnel.
const char* ACCESS_PIN = SECRET_ACCESS_PIN;  // diisi di secrets.h

// Nama alamat lokal: http://notes.local
const char* HOST_NAME = "notes";
// =====================================================

const char* DATA_FILE = "/data.json";
const char* TMP_FILE  = "/data.tmp";
const size_t MAX_BODY = 30000;
const unsigned long WIFI_TIMEOUT_MS = 20000UL;

WebServer server(80);

// ---------------------- Halaman web ----------------------
const char PAGE[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="id">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<title>Catatan ESP32</title>
<style>
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
html,body{margin:0;height:100%;color:#fff;font-family:system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;
  background:linear-gradient(135deg,#0f0c29,#302b63,#24243e);overflow:hidden}
.blobs i{position:fixed;width:44vmax;height:44vmax;border-radius:50%;filter:blur(80px);opacity:.42;z-index:0;
  animation:drift 20s ease-in-out infinite alternate}
.blobs i:nth-child(1){background:#7c3aed;top:-15vmax;left:-10vmax}
.blobs i:nth-child(2){background:#0ea5e9;bottom:-18vmax;right:-12vmax;animation-delay:-7s}
.blobs i:nth-child(3){background:#ec4899;top:30%;left:45%;width:30vmax;height:30vmax;animation-delay:-13s;opacity:.28}
@keyframes drift{to{transform:translate(8vmax,6vmax) scale(1.2)}}
#cf{position:fixed;inset:0;pointer-events:none;z-index:5}
main{position:relative;z-index:1;height:100%;display:flex;align-items:center;justify-content:center;padding:12px}
.card{width:min(94vw,470px);height:min(92vh,720px);display:flex;flex-direction:column;padding:20px 20px 16px;
  border-radius:28px;background:rgba(255,255,255,.09);border:1px solid rgba(255,255,255,.18);
  -webkit-backdrop-filter:blur(20px);backdrop-filter:blur(20px);box-shadow:0 24px 70px rgba(0,0,0,.45);
  animation:enter .8s cubic-bezier(.2,.9,.3,1.2) both}
@keyframes enter{from{opacity:0;transform:translateY(36px) scale(.95)}to{opacity:1;transform:none}}
header{display:flex;align-items:center;justify-content:space-between}
h1{font-size:1.25rem;margin:0}
.st{font-size:.76rem;padding:4px 10px;border-radius:999px;background:rgba(255,255,255,.12);transition:color .3s}
.st.ok{color:#86efac}.st.save{color:#fde68a}.st.off{color:#fca5a5}
.tabs{display:flex;gap:6px;margin:14px 0 12px;padding:4px;border-radius:14px;background:rgba(0,0,0,.22)}
.tabs button{flex:1;border:0;padding:9px;border-radius:11px;background:transparent;color:#cbd5e1;font-size:.9rem;
  cursor:pointer;transition:all .25s}
.tabs button.on{background:linear-gradient(135deg,#8b5cf6,#38bdf8);color:#fff;font-weight:700;box-shadow:0 4px 14px rgba(99,102,241,.5)}
section{flex:1;min-height:0;display:flex;flex-direction:column}
section[hidden]{display:none}
.prog{height:8px;border-radius:8px;background:rgba(255,255,255,.12);overflow:hidden}
#pb{height:100%;width:0;border-radius:8px;background:linear-gradient(90deg,#34d399,#38bdf8);transition:width .6s cubic-bezier(.3,1.3,.5,1)}
.sub{font-size:.8rem;color:#cbd5e1;margin:6px 2px 10px}
.add{display:flex;gap:8px}
.add input{flex:1;min-width:0;padding:12px 14px;border-radius:14px;border:1px solid rgba(255,255,255,.2);
  background:rgba(255,255,255,.1);color:#fff;font-size:.95rem;outline:none;transition:border .2s,box-shadow .2s}
.add input:focus{border-color:#a78bfa;box-shadow:0 0 0 3px rgba(167,139,250,.3)}
input::placeholder,textarea::placeholder{color:#94a3b8}
.add button{width:48px;border:0;border-radius:14px;background:linear-gradient(135deg,#8b5cf6,#38bdf8);color:#fff;
  font-size:1.6rem;cursor:pointer;transition:transform .15s}
.add button:active{transform:scale(.9) rotate(90deg)}
.shake{animation:shake .4s}
@keyframes shake{20%,60%{transform:translateX(-7px)}40%,80%{transform:translateX(7px)}}
.filters{display:flex;gap:6px;margin:12px 0 4px}
.filters button{border:0;padding:6px 13px;border-radius:999px;background:rgba(255,255,255,.1);color:#e2e8f0;
  font-size:.8rem;cursor:pointer;transition:all .2s}
.filters button.on{background:#fff;color:#312e81;font-weight:700}
#list{list-style:none;margin:6px 0;padding:0 2px 0 0;flex:1;overflow-y:auto;min-height:0}
.item{display:flex;align-items:center;gap:12px;padding:11px 12px;margin:8px 0;border-radius:16px;
  background:rgba(255,255,255,.08);transition:background .2s,transform .2s}
.item:hover{background:rgba(255,255,255,.14)}
.item.new{animation:slidein .4s cubic-bezier(.2,.9,.3,1.3)}
.item.out{animation:slideout .22s forwards}
@keyframes slidein{from{opacity:0;transform:translateX(-30px) scale(.9)}to{opacity:1;transform:none}}
@keyframes slideout{to{opacity:0;transform:translateX(40px) scale(.9)}}
.chk{flex:none;width:28px;height:28px;border-radius:50%;border:2px solid rgba(255,255,255,.5);background:transparent;
  padding:0;cursor:pointer;display:flex;align-items:center;justify-content:center;transition:all .3s}
.chk svg{width:18px;height:18px;fill:none;stroke:#fff;stroke-width:3.2;stroke-linecap:round;stroke-linejoin:round;
  stroke-dasharray:24;stroke-dashoffset:24;transition:stroke-dashoffset .35s ease .1s}
.item.done .chk{background:linear-gradient(135deg,#34d399,#38bdf8);border-color:transparent;transform:scale(1.08)}
.item.done .chk svg{stroke-dashoffset:0}
.tx{flex:1;min-width:0;word-break:break-word;font-size:.97rem;position:relative;transition:opacity .3s}
.item.done .tx{opacity:.5;text-decoration:line-through}
.edit{flex:1;min-width:0;padding:6px 8px;border-radius:8px;border:1px solid #a78bfa;background:rgba(0,0,0,.25);color:#fff;font-size:.95rem;outline:none}
.ed,.del{flex:none;border:0;background:transparent;color:#cbd5e1;font-size:1.15rem;cursor:pointer;opacity:0;
  transition:opacity .2s,transform .2s;padding:2px 6px}
.item:hover .ed,.item:hover .del{opacity:.8}
.ed:hover{transform:scale(1.2)}.del:hover{color:#fca5a5;transform:scale(1.25) rotate(90deg);opacity:1}
@media (hover:none){.ed,.del{opacity:.65}}
.empty{text-align:center;color:#94a3b8;padding:30px 0;font-size:.9rem}
.empty b{display:block;font-size:2rem;margin-bottom:6px;animation:bob 2.6s ease-in-out infinite}
@keyframes bob{50%{transform:translateY(-6px)}}
.foot{display:flex;justify-content:space-between;align-items:center;font-size:.8rem;color:#cbd5e1;padding-top:6px}
.foot button{border:0;background:transparent;color:#fda4af;cursor:pointer;font-size:.8rem}
.foot button:hover{text-decoration:underline}
textarea{flex:1;min-height:0;width:100%;resize:none;padding:14px;border-radius:16px;border:1px solid rgba(255,255,255,.2);
  background:rgba(255,255,255,.08);color:#fff;font:inherit;font-size:.97rem;line-height:1.55;outline:none}
textarea:focus{border-color:#a78bfa;box-shadow:0 0 0 3px rgba(167,139,250,.3)}
.lock{position:fixed;inset:0;z-index:9;display:flex;align-items:center;justify-content:center;
  background:rgba(10,8,30,.82);-webkit-backdrop-filter:blur(10px);backdrop-filter:blur(10px)}
.lock[hidden]{display:none}
.lock>div{width:min(86vw,320px);padding:26px;border-radius:24px;text-align:center;background:rgba(255,255,255,.1);
  border:1px solid rgba(255,255,255,.2)}
.lock b{font-size:2.4rem;display:block;margin-bottom:6px}
.lock input{width:100%;padding:12px;margin:12px 0;border-radius:12px;border:1px solid rgba(255,255,255,.25);
  background:rgba(255,255,255,.1);color:#fff;font-size:1.1rem;text-align:center;letter-spacing:6px;outline:none}
.lock button{width:100%;padding:11px;border:0;border-radius:12px;color:#fff;font-weight:700;cursor:pointer;
  background:linear-gradient(135deg,#8b5cf6,#38bdf8)}
#lmsg{color:#fca5a5;font-size:.82rem;min-height:1.2em}
</style>
</head>
<body>
<div class="blobs"><i></i><i></i><i></i></div>
<canvas id="cf"></canvas>
<main>
 <div class="card">
  <header><h1>&#128221; Catatan ESP32</h1><span id="st" class="st">&#9679; Memuat...</span></header>
  <div class="tabs"><button data-t="todo" class="on">&#9989; Tugas</button><button data-t="note">&#128212; Catatan</button></div>

  <section id="p-todo">
   <div class="prog"><div id="pb"></div></div>
   <div class="sub" id="pt">0 dari 0 selesai</div>
   <div class="add"><input id="in" placeholder="Tambah tugas baru..." maxlength="120" autocomplete="off"><button id="addb" aria-label="Tambah">+</button></div>
   <div class="filters" id="flt"><button data-f="all" class="on">Semua</button><button data-f="act">Aktif</button><button data-f="done">Selesai</button></div>
   <ul id="list"></ul>
   <div class="foot"><span id="left"></span><button id="clr">Hapus yang selesai</button></div>
  </section>

  <section id="p-note" hidden>
   <textarea id="note" maxlength="8000" placeholder="Tulis catatan apa saja di sini... tersimpan otomatis."></textarea>
   <div class="sub" id="cc">0 karakter</div>
  </section>
 </div>
</main>

<div class="lock" id="lock" hidden><div id="lbox">
 <b>&#128274;</b>Masukkan PIN
 <input id="pin" type="password" inputmode="numeric" autocomplete="off">
 <div id="lmsg"></div>
 <button id="lgo">Buka</button>
</div></div>

<script>
const $=id=>document.getElementById(id);
let st={todos:[],note:''},filter='all',dirty=false,lastTxt='',saveT=null,ver=0,newId=null,pin='';
try{pin=sessionStorage.getItem('pin')||'';}catch(e){}
const noteEl=$('note');

/* ---------- status ---------- */
function setSt(k){
 const s=$('st');s.className='st '+k;
 s.textContent=k==='ok'?'\u25CF Tersimpan':k==='save'?'\u25CF Menyimpan...':'\u25CF Terputus';
}

/* ---------- komunikasi dengan ESP32 ---------- */
async function load(){
 try{
  const r=await fetch('/load?pin='+encodeURIComponent(pin),{cache:'no-store'});
  if(r.status===401){showLock(pin!=='');return;}
  const t=await r.text();
  hideLock();
  const editing=!!document.querySelector('.edit')||document.activeElement===noteEl;
  if(dirty||editing||t===lastTxt){if(!dirty)setSt('ok');return;}
  const d=JSON.parse(t);
  st={todos:Array.isArray(d.todos)?d.todos:[],note:typeof d.note==='string'?d.note:''};
  lastTxt=t;noteEl.value=st.note;cnt();render();setSt('ok');
 }catch(e){setSt('off');}
}
function touch(){
 dirty=true;ver++;setSt('save');
 clearTimeout(saveT);saveT=setTimeout(doSave,450);
}
async function doSave(){
 const body=JSON.stringify(st),v=ver;
 try{
  const r=await fetch('/save?pin='+encodeURIComponent(pin),{method:'POST',headers:{'Content-Type':'text/plain'},body:body});
  if(r.status===401){showLock(true);return;}
  if(!r.ok)throw 0;
  lastTxt=body;
  if(v===ver){dirty=false;setSt('ok');}
 }catch(e){setSt('off');clearTimeout(saveT);saveT=setTimeout(doSave,3000);}
}

/* ---------- PIN ---------- */
function showLock(wrong){
 $('lock').hidden=false;
 if(wrong){$('lmsg').textContent='PIN salah';const b=$('lbox');b.classList.remove('shake');void b.offsetWidth;b.classList.add('shake');}
}
function hideLock(){$('lock').hidden=true;}
function tryPin(){
 pin=$('pin').value;try{sessionStorage.setItem('pin',pin);}catch(e){}
 $('pin').value='';load();
}
$('lgo').onclick=tryPin;
$('pin').onkeydown=e=>{if(e.key==='Enter')tryPin();};

/* ---------- tampilan ---------- */
function stats(){
 const total=st.todos.length,done=st.todos.filter(t=>t.d).length;
 $('pb').style.width=(total?done/total*100:0)+'%';
 $('pt').textContent=done+' dari '+total+' selesai'+(total&&done===total?' \uD83C\uDF89':'');
 $('left').textContent=(total-done)+' tugas tersisa';
 $('clr').style.visibility=done?'visible':'hidden';
}
function render(){
 const L=$('list');L.innerHTML='';
 const items=st.todos.filter(t=>filter==='all'||(filter==='act'?!t.d:t.d));
 if(!items.length){
  const li=document.createElement('li');li.className='empty';
  li.innerHTML='<b>'+(filter==='done'?'\uD83D\uDCAD':'\u2728')+'</b>'+(filter==='done'?'Belum ada yang selesai':'Belum ada tugas. Tambahkan satu!');
  L.appendChild(li);
 }
 items.forEach(t=>{
  const li=document.createElement('li');
  li.className='item'+(t.d?' done':'')+(t.id===newId?' new':'');li.dataset.id=t.id;
  li.innerHTML='<button class="chk" aria-label="Selesai"><svg viewBox="0 0 24 24"><path d="M5 12.5l4.5 4.5L19 7.5"/></svg></button>'+
   '<span class="tx"></span><button class="ed" aria-label="Edit">\u270E</button><button class="del" aria-label="Hapus">\u00D7</button>';
  li.querySelector('.tx').textContent=t.t;
  L.appendChild(li);
 });
 newId=null;stats();
}
function cnt(){$('cc').textContent=noteEl.value.length+' karakter';}

/* ---------- aksi tugas ---------- */
function addTodo(){
 const inp=$('in'),v=inp.value.trim();
 if(!v||st.todos.length>=100){inp.classList.remove('shake');void inp.offsetWidth;inp.classList.add('shake');return;}
 const id=Date.now().toString(36)+Math.random().toString(36).slice(2,5);
 st.todos.unshift({id:id,t:v,d:false});newId=id;inp.value='';
 if(filter==='done')setFilter('all');
 touch();render();
}
$('addb').onclick=addTodo;
$('in').onkeydown=e=>{if(e.key==='Enter')addTodo();};

function startEdit(li,t){
 const sp=li.querySelector('.tx');if(!sp)return;
 const inp=document.createElement('input');inp.className='edit';inp.value=t.t;inp.maxLength=120;
 sp.replaceWith(inp);inp.focus();inp.select();
 let fin=false;
 const end=ok=>{if(fin)return;fin=true;const v=inp.value.trim();if(ok&&v&&v!==t.t){t.t=v;touch();}render();};
 inp.onblur=()=>end(true);
 inp.onkeydown=ev=>{if(ev.key==='Enter')end(true);if(ev.key==='Escape')end(false);};
}
$('list').addEventListener('click',e=>{
 const li=e.target.closest('.item');if(!li)return;
 const t=st.todos.find(x=>x.id===li.dataset.id);if(!t)return;
 if(e.target.closest('.chk')){
  t.d=!t.d;li.classList.toggle('done',t.d);touch();stats();
  if(t.d&&st.todos.every(x=>x.d))confetti();
  if(filter!=='all')setTimeout(render,380);
 }else if(e.target.closest('.del')){
  li.classList.add('out');
  setTimeout(()=>{st.todos=st.todos.filter(x=>x.id!==t.id);touch();render();},220);
 }else if(e.target.closest('.ed')){startEdit(li,t);}
});
$('list').addEventListener('dblclick',e=>{
 const sp=e.target.closest('.tx');if(!sp)return;
 const li=sp.closest('.item'),t=st.todos.find(x=>x.id===li.dataset.id);
 if(t)startEdit(li,t);
});
function setFilter(f){
 filter=f;document.querySelectorAll('#flt button').forEach(b=>b.classList.toggle('on',b.dataset.f===f));render();
}
$('flt').onclick=e=>{const b=e.target.closest('button');if(b)setFilter(b.dataset.f);};
$('clr').onclick=()=>{st.todos=st.todos.filter(t=>!t.d);touch();render();};

/* ---------- tab & catatan ---------- */
document.querySelector('.tabs').onclick=e=>{
 const b=e.target.closest('button');if(!b)return;
 document.querySelectorAll('.tabs button').forEach(x=>x.classList.toggle('on',x===b));
 $('p-todo').hidden=b.dataset.t!=='todo';$('p-note').hidden=b.dataset.t!=='note';
 if(b.dataset.t==='note')noteEl.focus();
};
noteEl.oninput=()=>{st.note=noteEl.value;cnt();touch();};

/* ---------- konfeti ---------- */
const cf=$('cf'),cc2=cf.getContext('2d');let P=[],run=false;
function confetti(){
 cf.width=innerWidth;cf.height=innerHeight;
 for(let i=0;i<100;i++)P.push({x:innerWidth/2,y:innerHeight*.4,vx:(Math.random()-.5)*15,vy:Math.random()*-13-3,
  r:Math.random()*6+3,c:'hsl('+(Math.random()*360|0)+',90%,65%)',a:Math.random()*6,va:(Math.random()-.5)*.4,l:1});
 if(!run){run=true;requestAnimationFrame(cfLoop);}
}
function cfLoop(){
 cc2.clearRect(0,0,cf.width,cf.height);
 P.forEach(p=>{p.x+=p.vx;p.y+=p.vy;p.vy+=.35;p.vx*=.99;p.a+=p.va;p.l-=.007;
  cc2.save();cc2.translate(p.x,p.y);cc2.rotate(p.a);cc2.globalAlpha=Math.max(p.l,0);cc2.fillStyle=p.c;
  cc2.fillRect(-p.r/2,-p.r/2,p.r,p.r*1.6);cc2.restore();});
 P=P.filter(p=>p.l>0&&p.y<cf.height+30);
 if(P.length)requestAnimationFrame(cfLoop);else{run=false;cc2.clearRect(0,0,cf.width,cf.height);}
}

render();load();setInterval(load,4000);
</script>
</body>
</html>
)rawliteral";

// ---------------------- Fungsi bantu ----------------------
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

bool authed() {
  if (strlen(ACCESS_PIN) == 0) return true;
  return server.arg("pin") == String(ACCESS_PIN);
}

// ---------------------- Handler web ----------------------
void handleRoot() {
  server.send_P(200, "text/html", PAGE);
}

void handleLoad() {
  if (!authed()) {
    server.send(401, "text/plain", "pin");
    return;
  }
  server.sendHeader("Cache-Control", "no-store");
  if (LittleFS.exists(DATA_FILE)) {
    File f = LittleFS.open(DATA_FILE, "r");
    server.streamFile(f, "application/json");
    f.close();
  } else {
    server.send(200, "application/json", "{\"todos\":[],\"note\":\"\"}");
  }
}

void handleSave() {
  if (!authed()) {
    server.send(401, "text/plain", "pin");
    return;
  }
  String body = server.arg("plain");
  if (body.length() < 2 || body.length() > MAX_BODY || body[0] != '{') {
    server.send(400, "text/plain", "bad request");
    return;
  }

  // Tulis ke file sementara dulu, lalu ganti file utama (lebih aman kalau listrik mati)
  File f = LittleFS.open(TMP_FILE, "w");
  if (!f) {
    server.send(500, "text/plain", "fs error");
    return;
  }
  size_t written = f.print(body);
  f.close();
  if (written != body.length()) {
    LittleFS.remove(TMP_FILE);
    server.send(500, "text/plain", "write error");
    return;
  }
  LittleFS.remove(DATA_FILE);
  LittleFS.rename(TMP_FILE, DATA_FILE);

  Serial.printf("Disimpan: %u byte\n", (unsigned)body.length());
  server.send(200, "text/plain", "ok");
}

void handleNotFound() {
  server.send(404, "text/plain", "Not found");
}

// ---------------------- Arduino ----------------------
void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\n=== ESP32 Catatan & To-Do ===");

  if (!LittleFS.begin(true)) {  // true = format otomatis kalau belum ada
    Serial.println("LittleFS gagal dimulai!");
  } else {
    Serial.printf("Penyimpanan: terpakai %u / %u byte\n",
                  (unsigned)LittleFS.usedBytes(), (unsigned)LittleFS.totalBytes());
  }

  while (!connectWiFi()) {
    Serial.println("Coba lagi 5 detik... (cek SSID/password, hanya WiFi 2.4 GHz)");
    delay(5000);
  }

  if (MDNS.begin(HOST_NAME)) {
    MDNS.addService("http", "tcp", 80);
    Serial.printf("Atau buka: http://%s.local\n", HOST_NAME);
  }

  server.on("/", HTTP_GET, handleRoot);
  server.on("/load", HTTP_GET, handleLoad);
  server.on("/save", HTTP_POST, handleSave);
  server.onNotFound(handleNotFound);
  server.begin();
  Serial.println("Web server berjalan.");
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi terputus, menyambung ulang...");
    connectWiFi();
  }
  server.handleClient();
}
