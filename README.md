### Live Demo Monitoring Air

[![Live Demo](https://img.shields.io/badge/Live_Demo-Buka_Dashboard-007bff?style=for-the-badge)](https://wedexyz.github.io/monitoring_air/)

<a href="https://wedexyz.github.io/monitoring_air/" target="_blank">
  <img src="https://api.microlink.io/?url=https://wedexyz.github.io/monitoring_air/&screenshot=true&meta=false&embed=screenshot.url" alt="Preview Monitoring Air" width="500" />
</a>

---

## Fitur Utama

* **Monitoring 3 Parameter Air:** Mengukur nilai **pH**, **TDS (ppm)** dengan kompensasi suhu, dan **Suhu (°C)** menggunakan sensor thermocouple **MAX6675**.
* **Kontrol Mode & Relay Otomatis:** Mendukung perpindahan mode kerja (**Standby**, **pH**, **TDS**, **Suhu**, dan **Menu WiFi**) dengan pengendalian relay yang disesuaikan untuk menghindari interferensi pembacaan sensor.
* **Kalibrasi Lokal & Cloud (EEPROM):** Nilai *offset* kalibrasi pH, faktor pengali TDS, dan *offset* suhu dapat diatur langsung lewat tombol fisik maupun dari dashboard web, lalu tersimpan permanen di **EEPROM** Arduino Nano.
* **Konfigurasi WiFi Tanpa Hardcode (`WiFiManager`):** ESP8266 otomatis menyimpan jaringan WiFi terakhir yang aktif. Jika jaringan tidak ditemukan atau ingin berpindah WiFi, ESP8266 membuka portal web lokal (`Setup-SensorAir`) dengan alamat IP yang langsung ditampilkan pada LCD 16x2.
* **Pemindaian WiFi via Tombol Fisik:** Daftar jaringan WiFi yang tersedia di sekitar alat dapat dipindai (*scan*) dan digulir langsung di layar LCD menggunakan tombol **Mode/Next/Prev**.
* **Sinkronisasi Real-Time Firebase:** Data sensor dikirim ke **Firebase Realtime Database** setiap 2 detik, sementara perintah kontrol mode dan kalibrasi dari web diperiksa secara berkala oleh ESP8266.

---

## Cara Menjalankan

### 1. Persiapan Hardware & Wiring
Hubungkan komponen sesuai konfigurasi pin berikut:
* **Arduino Nano:**
  * Sensor pH → `A0`
  * Sensor TDS → `A1`
  * MAX6675 → `CLK: D11`, `CS: D8`, `DO: D12`
  * LCD 16x2 I2C → `SDA: A4`, `SCL: A5` (alamat `0x27` atau `0x3F`)
  * Tombol (`INPUT_PULLUP`) → `Mode: D10`, `Naik (+): D9`, `Turun (-): D7`
  * Relay → `Relay 1 (pH): D5`, `Relay 2 (TDS): D4`
* **Komunikasi Serial (Nano ↔ ESP8266):** Hubungkan `TX` Nano ke `RX` ESP8266 (disarankan melalui *voltage divider* ke level 3.3V), `RX` Nano ke `TX` ESP8266, serta satukan jalur `GND`.

### 2. Upload Firmware
1. **Arduino Nano:** Instal library `LiquidCrystal_I2C` dan `MAX6675`, lalu upload file `nanov3.ino` ke board Arduino Nano.
2. **ESP8266:** Instal library `WiFiManager` (oleh *tzapu*) dan `Firebase Arduino Client Library for ESP8266 and ESP32`. Pastikan konfigurasi `API_KEY`, `DATABASE_URL`, `USER_EMAIL`, dan `USER_PASSWORD` sudah sesuai dengan proyek Firebase Anda, lalu upload file `esp8266.ino` (upload speed disarankan `115200`).

### 3. Pengaturan WiFi & Kalibrasi
1. **Koneksi Pertama Kali:** Nyalakan alat. Jika belum ada WiFi tersimpan, LCD akan menampilkan `SetupWiFi:Sensor` dan `IP:192.168.4.1`.
2. Hubungkan HP/laptop ke hotspot **`Setup-SensorAir`**, buka browser ke **`http://192.168.4.1`**, pilih jaringan WiFi, masukkan kata sandi, lalu klik **Save**.
3. **Cek/Ganti WiFi:**
   * Masuk ke **`MENU WIFI`** melalui **Tombol 1 (`D10`)**, lalu tekan **Tombol 2 (`D9`)** untuk memindai daftar WiFi yang tersedia.
   * Tekan **Tombol 3 (`D7`)** saat berada di mode **Standby** atau **Menu WiFi** untuk membuka ulang portal setup `192.168.4.1`.
4. **Monitoring & Kalibrasi:** Buka halaman dashboard di **[https://wedexyz.github.io/monitoring_air/](https://wedexyz.github.io/monitoring_air/)** untuk memantau data secara langsung atau menyesuaikan kalibrasi dari jarak jauh.
