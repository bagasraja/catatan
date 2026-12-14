#!/usr/bin/env python3
"""
Membuat demo statis untuk GitHub Pages dari halaman web di dalam file .ino.
Halaman asli memanggil ESP32 (/data, /load, /save). Di demo, panggilan itu
dialihkan ke data simulasi di browser, jadi tampilan & animasinya sama persis.

Jalankan dari root repo:  python3 tools/build_demo.py
"""
import json, re, pathlib

ROOT = pathlib.Path(__file__).resolve().parent.parent

BANNER = ('<div style="position:fixed;z-index:20;top:10px;left:10px;padding:5px 11px;border-radius:999px;'
          'background:rgba(0,0,0,.5);color:#fff;font:12px system-ui;pointer-events:none">'
          'Demo &middot; data simulasi (bukan dari ESP32)</div>')

def page_from_ino(path):
    src = (ROOT / path).read_text(encoding="utf-8")
    m = re.search(r'R"rawliteral\((.*?)\)rawliteral"', src, re.S)
    if not m:
        raise SystemExit("PAGE tidak ditemukan di " + path)
    return m.group(1)

def build(ino, out, shim):
    html = page_from_ino(ino)
    html = html.replace("<body>", "<body>" + BANNER, 1)
    html = html.replace("<script>", "<script>" + shim + "</script>\n<script>", 1)
    dest = ROOT / out
    dest.parent.mkdir(parents=True, exist_ok=True)
    dest.write_text(html, encoding="utf-8")
    print("ditulis:", out, len(html), "byte")

WEATHER_SHIM = """(function(){
const J=o=>new Response(JSON.stringify(o),{status:200,headers:{'Content-Type':'application/json'}});
const real=window.fetch.bind(window);
window.fetch=function(u,o){
 u=String(u);
 if(u.indexOf('/data')===0){
  const n=new Date();
  return Promise.resolve(J({synced:true,h:n.getHours(),mi:n.getMinutes(),s:n.getSeconds(),y:n.getFullYear(),
   mo:n.getMonth(),d:n.getDate(),wd:n.getDay(),ok:true,temp:29.4,hum:72,wind:9.5,code:2}));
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
    "note": "Ini halaman demo. Datamu hanya tersimpan di browser ini (localStorage).\n"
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

build("esp32_weather_clock/esp32_weather_clock.ino", "docs/weather/index.html", WEATHER_SHIM)
build("esp32_notes/esp32_notes.ino", "docs/notes/index.html", NOTES_SHIM)
(ROOT / "docs" / ".nojekyll").write_text("")
