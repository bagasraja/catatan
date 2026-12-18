// Salin file ini menjadi "secrets.h" (di folder yang sama), lalu isi datamu.
// secrets.h sudah masuk .gitignore, jadi password WiFi TIDAK ikut ke GitHub.
#pragma once
#define SECRET_WIFI_SSID "NAMA_WIFI_KAMU"
#define SECRET_WIFI_PASS "PASSWORD_WIFI_KAMU"

// ---- MQTT (opsional) ----
// Isi topik dengan kode acak yang sulit ditebak (huruf kecil, angka, tanda -), misalnya "bagas-k7x2q9".
// Broker publik bisa dibaca siapa saja yang tahu topiknya, jadi anggap topik ini seperti kata sandi.
// Kosongkan "" untuk mematikan MQTT (halaman di ESP32 tetap jalan seperti biasa).
#define SECRET_MQTT_TOPIC ""
#define SECRET_MQTT_HOST  "broker.emqx.io"
#define SECRET_MQTT_PORT  1883
// Alamat frontend di GitHub Pages (opsional, hanya untuk dicetak di Serial Monitor), contoh:
// #define SECRET_FRONTEND_URL "https://USERNAME.github.io/REPO/weather/"
