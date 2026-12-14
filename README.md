# ESP32 Projects

Dua proyek ESP32 yang hanya butuh **board ESP32 saja** (tanpa sensor atau modul tambahan).
Halaman webnya disajikan langsung oleh ESP32 dan bisa dibuka dari HP atau laptop di WiFi yang sama.

| Proyek | Isi |
|---|---|
| [`esp32_weather_clock`](esp32_weather_clock) | Jam (NTP) + cuaca (Open-Meteo, tanpa API key) dengan langit beranimasi: matahari, bulan, hujan, petir, kabut. Ada simulasi cuaca, putar waktu, dan efek sentuh. |
| [`esp32_notes`](esp32_notes) | Daftar tugas + catatan bebas yang disimpan di flash (LittleFS), sinkron antar perangkat, dengan PIN opsional. |

**Demo live:** `https://USERNAME.github.io/REPO_NAME/` (data simulasi, bukan dari ESP32)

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

## Akses dari internet (opsional)

ESP32 tidak bisa menjalankan `cloudflared` sendiri. Jalankan Cloudflare Tunnel di perangkat lain
(laptop atau Raspberry Pi) yang satu jaringan dengan ESP32, dengan Service URL `http://IP_ESP32:80`.
Untuk proyek catatan, isi `SECRET_ACCESS_PIN` di `secrets.h` supaya tidak sembarang orang bisa mengedit.

## Demo GitHub Pages

Folder `docs/` berisi demo statis yang dibuat dari halaman di dalam sketch.
Setelah mengubah halaman di file `.ino`, perbarui demo dengan:

```bash
python3 tools/build_demo.py
```

Aktifkan di GitHub: **Settings → Pages → Build and deployment → Source: Deploy from a branch →
Branch: `main`, folder: `/docs` → Save.**

## Lisensi

MIT, lihat [LICENSE](LICENSE).
