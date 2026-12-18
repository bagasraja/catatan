# ESP32 Projects

Dua proyek ESP32 yang hanya butuh **board ESP32 saja** (tanpa sensor atau modul tambahan).
Halaman webnya disajikan langsung oleh ESP32 dan bisa dibuka dari HP atau laptop di WiFi yang sama.

| Proyek | Isi |
|---|---|
| [`esp32_weather_clock`](esp32_weather_clock) | Jam (NTP) + cuaca (Open-Meteo, tanpa API key) dengan langit beranimasi: matahari, bulan, hujan, petir, kabut. Ada meter **kecerahan hari** (radiasi matahari, perkiraan lux, indeks UV, tutupan awan), simulasi cuaca, putar waktu, dan efek sentuh. |
| [`esp32_notes`](esp32_notes) | Daftar tugas + catatan bebas yang disimpan di flash (LittleFS), sinkron antar perangkat, dengan PIN opsional. |

**Versi web (GitHub Pages):** https://bagasraja.github.io/catatan/

- *Jam & Cuaca* berjalan mandiri di browser: waktu dari perangkatmu, cuaca asli dari Open-Meteo (default Surabaya, ganti dengan `weather/?lat=-6.2&lon=106.8`). ESP32 tidak diperlukan.
- *Catatan* di versi web tersimpan di browser perangkat itu saja. Untuk data yang tersimpan di ESP32 dan sinkron antar perangkat, buka halaman dari ESP32 (atau lewat Cloudflare Tunnel).

## Cara pakai (Arduino IDE)

1. Install dukungan ESP32: **Tools → Board → Boards Manager**, cari `esp32` buatan *Espressif Systems*.
2. Buka salah satu folder proyek (nama folder harus sama dengan nama file `.ino`).
3. Salin `secrets.example.h` menjadi `secrets.h` di folder yang sama, lalu isi WiFi kamu (hanya 2.4 GHz):
   ```cpp
   #define SECRET_WIFI_SSID "NAMA_WIFI_KAMU"
   #define SECRET_WIFI_PASS "PASSWORD_WIFI_KAMU"
   ```
   `secrets.h` ada di `.gitignore`, jadi tidak ikut ter-upload ke GitHub.
4. Pilih board **ESP32 Dev Module** dan port yang benar, lalu **Upload**. Kalau gagal menyambung, tahan tombol **BOOT** saat muncul `Connecting....`.
5. Buka **Serial Monitor** (115200 baud), tekan **EN**, lalu buka alamat IP yang tertulis di browser.

Untuk jam & cuaca, ubah `LAT`, `LON`, dan `GMT_OFFSET_SEC` di bagian atas sketch sesuai lokasimu.

## Frontend di GitHub Pages + data dari ESP32 lewat MQTT

Alur: **ESP32 → broker MQTT → browser (halaman di GitHub Pages)**.

```
ESP32 --MQTT (TCP 1883)--> broker.emqx.io <--MQTT over WebSocket (wss 8084)-- browser
```

Browser tidak bisa bicara MQTT biasa, jadi halaman memakai MQTT lewat WebSocket (`wss://`, wajib karena GitHub Pages adalah HTTPS).
Library `mqtt.js` sudah disertakan di `docs/vendor/`, jadi tidak ada ketergantungan ke CDN.

**Langkah 1: jalankan lokal dulu.** Upload sketch tanpa mengisi topik MQTT. Halaman tetap disajikan oleh ESP32 di IP-nya, seperti biasa.

**Langkah 2: aktifkan MQTT.**
1. Pasang library **PubSubClient** (Arduino IDE: Tools → Manage Libraries → cari `PubSubClient` oleh Nick O'Leary).
   PlatformIO: tambahkan `lib_deps = knolleary/PubSubClient` di `platformio.ini`.
   Tidak mau MQTT? Ubah `#define USE_MQTT 1` menjadi `0` di sketch.
2. Di `secrets.h`, isi topik dengan kode acak milikmu (lihat `secrets.example.h`):
   ```cpp
   #define SECRET_MQTT_TOPIC "bagas-k7x2q9"
   #define SECRET_MQTT_HOST  "broker.emqx.io"
   #define SECRET_MQTT_PORT  1883
   ```
3. Upload ulang. Serial Monitor akan menampilkan `MQTT: ... tersambung` dan `MQTT publish OK`.
4. Buka halaman di GitHub Pages dengan topikmu: `https://USERNAME.github.io/REPO/weather/?t=bagas-k7x2q9`
   Topik diingat browser, jadi lain kali cukup buka `/weather/`. Pakai `?t=off` untuk kembali ke mode mandiri.

Label kecil di pojok kiri atas halaman menunjukkan status: *ESP32 online* atau *offline* dan umur data terakhir.

**Topik MQTT:** `<topik>/state` (data cuaca + zona waktu, retained, dikirim tiap 30 detik dan saat cuaca diperbarui) dan
`<topik>/status` (`online` / `offline`, offline otomatis lewat Last Will).

**Catatan keamanan:** broker publik tidak punya login. Siapa pun yang tahu topikmu bisa membaca (dan mengirim data palsu).
Anggap topik seperti kata sandi: acak dan panjang, jangan pakai kata yang mudah ditebak. Data yang dikirim hanya cuaca dan zona waktu.
Broker gratis juga tidak menjamin layanan selalu aktif. Untuk penggunaan serius, pakai broker pribadi (misalnya HiveMQ Cloud atau Mosquitto sendiri) dan ganti
`SECRET_MQTT_HOST`/`SECRET_MQTT_PORT` serta `&broker=wss://...` di URL.

## Akses dari internet (opsional)

ESP32 tidak bisa menjalankan `cloudflared` sendiri. Jalankan Cloudflare Tunnel di perangkat lain
(laptop atau Raspberry Pi) yang satu jaringan dengan ESP32, dengan Service URL `http://IP_ESP32:80`.
Untuk proyek catatan, isi `SECRET_ACCESS_PIN` di `secrets.h` supaya tidak sembarang orang bisa mengedit.

## Versi web (GitHub Pages)

Folder `docs/` berisi versi web statis yang dibuat dari halaman di dalam sketch.
Setelah mengubah halaman di file `.ino`, perbarui demo dengan:

```bash
python3 tools/build_demo.py
```

Aktifkan di GitHub: **Settings → Pages → Build and deployment → Source: Deploy from a branch →
Branch: `main`, folder: `/docs` → Save.**

## Lisensi

MIT, lihat [LICENSE](LICENSE).
