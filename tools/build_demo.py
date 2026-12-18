#!/usr/bin/env python3
"""
Membuat versi web statis (GitHub Pages) dari halaman di dalam file .ino.

- Jam & Cuaca : dua mode dalam satu halaman
    * tanpa parameter  -> mandiri: waktu dari perangkat pengunjung, cuaca dari Open-Meteo.
    * ?t=<topik>       -> mode MQTT: data dikirim ESP32 lewat broker (MQTT over WebSocket).
                          Opsi: &broker=wss://host:port/mqtt   |  ?t=off untuk kembali ke mode mandiri.
    Lokasi mode mandiri: weather/?lat=-6.2&lon=106.8
- Catatan     : data disimpan di localStorage browser (per perangkat).

Jalankan dari root repo:  python3 tools/build_demo.py
"""
import json, re, pathlib

ROOT = pathlib.Path(__file__).resolve().parent.parent

def banner(text):
    return ('<div id="modebanner" style="position:fixed;z-index:20;top:10px;left:10px;padding:5px 11px;border-radius:999px;'
            'background:rgba(0,0,0,.5);color:#fff;font:12px system-ui;pointer-events:none">'
            + text + '</div>')

def page_from_ino(path):
    src = (ROOT / path).read_text(encoding="utf-8")
    m = re.search(r'R"rawliteral\((.*?)\)rawliteral"', src, re.S)
    if not m:
        raise SystemExit("PAGE tidak ditemukan di " + path)
    return m.group(1)

def build(ino, out, shim, note, pre=""):
    html = page_from_ino(ino)
    html = html.replace("<body>", "<body>" + banner(note), 1)
    html = html.replace("<script>", pre + "<script>" + shim + "</script>\n<script>", 1)
    dest = ROOT / out
    dest.parent.mkdir(parents=True, exist_ok=True)
    dest.write_text(html, encoding="utf-8")
    print("ditulis:", out, len(html), "byte")

WEATHER_SHIM = """(function(){
const real=window.fetch.bind(window);
const J=o=>new Response(JSON.stringify(o),{status:200,headers:{'Content-Type':'application/json'}});
const q=new URLSearchParams(location.search);
const banner=document.getElementById('modebanner');
const say=t=>{if(banner)banner.innerHTML=t;};

/* ---------- Mode MQTT: ?t=<topik> ---------- */
let T=q.get('t');
try{
 if(T==='off'){T=null;localStorage.removeItem('wc-topic');}
 else if(T)localStorage.setItem('wc-topic',T);
 else T=localStorage.getItem('wc-topic');
}catch(e){}
const BROKER=q.get('broker')||'wss://broker.emqx.io:8084/mqtt';

if(T&&window.mqtt){
 let st=null,online='?',conn=false;
 const paint=()=>{
  let t='MQTT &middot; ';
  if(!conn)t+='menyambung ke broker...';
  else if(!st)t+='terhubung &middot; menunggu data ESP32...';
  else{
   const age=st.ts>0?Math.round(Date.now()/1000-st.ts):null;
   t+='ESP32 '+(online==='offline'?'offline':'online');
   if(age!==null&&age>=0)t+=' &middot; data '+(age<90?age+' dtk':Math.round(age/60)+' menit')+' lalu';
  }
  say(t);
 };
 const c=window.mqtt.connect(BROKER,{reconnectPeriod:3000,connectTimeout:8000,
  clientId:'wc-web-'+Math.random().toString(16).slice(2,10)});
 c.on('connect',()=>{conn=true;c.subscribe([T+'/state',T+'/status']);paint();});
 c.on('close',()=>{conn=false;paint();});
 c.on('error',()=>{});
 c.on('message',(top,m)=>{
  const s=m.toString();
  if(top===T+'/state'){try{st=JSON.parse(s);}catch(e){} if(window.poll)window.poll();}
  else if(top===T+'/status'){online=s;}
  paint();
 });
 setInterval(paint,1000);paint();
 window.fetch=async function(u,o){
  u=String(u);
  if(u.indexOf('/data')===0){
   if(!st)return J({synced:false,ok:false});
   // jam mengikuti zona waktu ESP32, dihitung dari jam browser
   const d=new Date(Date.now()+(st.tz||0)*1000);
   return J({synced:true,h:d.getUTCHours(),mi:d.getUTCMinutes(),s:d.getUTCSeconds(),y:d.getUTCFullYear(),
    mo:d.getUTCMonth(),d:d.getUTCDate(),wd:d.getUTCDay(),ok:!!st.ok,temp:st.temp,hum:st.hum,wind:st.wind,
    code:st.code,rad:st.rad,uv:st.uv,cloud:st.cloud,day:st.day});
  }
  return real(u,o);
 };
 return;
}
if(T)say('MQTT gagal dimuat &middot; memakai mode mandiri');

/* ---------- Mode mandiri (tanpa ESP32) ---------- */
const LAT=parseFloat(q.get('lat'))||-7.2575,LON=parseFloat(q.get('lon'))||112.7521;
const BASE='temperature_2m,relative_humidity_2m,weather_code,wind_speed_10m,is_day,cloud_cover';
let W={ok:false,temp:0,hum:0,wind:0,code:-1,rad:-1,uv:-1,cloud:-1,day:-1},last=0;
async function req(vars){
 const r=await real('https://api.open-meteo.com/v1/forecast?latitude='+LAT+'&longitude='+LON+'&current='+vars);
 if(!r.ok)throw new Error('http '+r.status);
 return (await r.json()).current;
}
async function getW(){
 if(W.ok&&Date.now()-last<600000)return;
 last=Date.now();
 try{
  let c;
  try{c=await req(BASE+',uv_index,shortwave_radiation');}catch(e){c=await req(BASE);}
  const nz=v=>(typeof v==='number'?v:-1);
  W={ok:true,temp:c.temperature_2m,hum:Math.round(c.relative_humidity_2m),wind:c.wind_speed_10m,code:c.weather_code,
   rad:nz(c.shortwave_radiation),uv:nz(c.uv_index),cloud:nz(c.cloud_cover),day:nz(c.is_day)};
 }catch(e){last=Date.now()-540000;}
}
window.fetch=async function(u,o){
 u=String(u);
 if(u.indexOf('/data')===0){
  await getW();
  const n=new Date();
  return J({synced:true,h:n.getHours(),mi:n.getMinutes(),s:n.getSeconds(),y:n.getFullYear(),
   mo:n.getMonth(),d:n.getDate(),wd:n.getDay(),ok:W.ok,temp:W.temp,hum:W.hum,wind:W.wind,code:W.code,
   rad:W.rad,uv:W.uv,cloud:W.cloud,day:W.day});
 }
 return real(u,o);
};
})();"""

DEFAULT_NOTES = {
    "todos": [
        {"id": "d1", "t": "Coba centang tugas ini", "d": False},
        {"id": "d2", "t": "Klik 2x (atau tombol \u270e) untuk mengedit", "d": False},
        {"id": "d3", "t": "Selesaikan semua tugas untuk melihat konfeti \U0001F389", "d": False},
        {"id": "d4", "t": "Upload sketch ke ESP32", "d": True},
    ],
    "note": "Ini versi web. Datamu tersimpan di browser perangkat ini saja (localStorage).\n"
            "Di ESP32 asli, data tersimpan di memori flash dan sinkron antar perangkat.",
}

NOTES_SHIM = """(function(){
const KEY='esp32-notes-demo',DEF=%s;
const real=window.fetch.bind(window);
window.fetch=function(u,o){
 u=String(u);
 if(u.indexOf('/load')===0){
  let t=null;try{t=localStorage.getItem(KEY);}catch(e){}
  return Promise.resolve(new Response(t||DEF,{status:200,headers:{'Content-Type':'application/json'}}));
 }
 if(u.indexOf('/save')===0){
  try{localStorage.setItem(KEY,o.body);}catch(e){}
  return Promise.resolve(new Response('ok',{status:200}));
 }
 return real(u,o);
};
})();""" % json.dumps(json.dumps(DEFAULT_NOTES, ensure_ascii=False))

build("esp32_weather_clock/esp32_weather_clock.ino", "docs/weather/index.html", WEATHER_SHIM,
      "Versi web &middot; waktu dari perangkatmu, cuaca dari Open-Meteo",
      pre='<script src="../vendor/mqtt.min.js"></script>\n')
build("esp32_notes/esp32_notes.ino", "docs/notes/index.html", NOTES_SHIM,
      "Versi web &middot; data tersimpan di browser ini")
(ROOT / "docs" / ".nojekyll").write_text("")
