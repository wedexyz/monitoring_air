#include <LiquidCrystal_I2C.h>
#include <EEPROM.h>
#include "max6675.h"

// ==================== STRUKTUR TOMBOL ====================
struct Tombol {
  int pin;
  bool statusStabil;
  bool bacaanTerakhir;
  unsigned long waktuUbah;
};

bool cekTombolDitekan(Tombol &btn);

// Inisialisasi LCD I2C (0x27 atau 0x3F)
LiquidCrystal_I2C lcd(0x27, 16, 2);

// ==================== ALAMAT EEPROM ====================
const int ADDR_PH   = 0;
const int ADDR_TDS  = 4;
const int ADDR_SUHU = 8;

// ==================== DEFINISI PIN TOMBOL ====================
const int tombol1 = 10; // Ganti Mode (0:Standby, 1:pH, 2:TDS, 3:Suhu, 4:Menu WiFi)
const int tombol2 = 9;  // Kalibrasi (+) / WiFi Next / Trigger Scan
const int tombol3 = 7;  // Kalibrasi (-) / WiFi Prev / Trigger AP Setup

const bool TOMBOL_ACTIVE_HIGH = false;

// ==================== DEFINISI PIN RELAY & SENSOR ====================
const int relay1 = 5;
const int relay2 = 4;
const int pinPH   = A0;
const int pinTDS  = A1;

const int thermoCLK = 11;
const int thermoCS  = 8;
const int thermoDO  = 12;
MAX6675 thermocouple(thermoCLK, thermoCS, thermoDO);

const float VREF = 5.0;
unsigned long waktuBacaSensor = 0;
const unsigned long intervalBaca = 1000;

// ==================== PARAMETER KALIBRASI ====================
float offsetKalibrasiPH = 0.00;
const float STEP_PH = 0.05;
const float MIN_PH  = -2.00;
const float MAX_PH  =  2.00;

float faktorKalibrasiTDS = 1.00;
const float STEP_TDS = 0.01;
const float MIN_TDS  = 0.01;
const float MAX_TDS  = 10.00;

float offsetKalibrasiSuhu = 0.0;
const float STEP_SUHU = 0.5;
const float MIN_SUHU  = -5.0;
const float MAX_SUHU  =  5.0;

float suhuAirTerakhir = 25.0;
const bool RELAY_ACTIVE_HIGH = false;

// Mode: 0=Standby, 1=pH, 2=TDS, 3=Suhu, 4=Menu WiFi
int pilihanMode = 0;
bool kondisiRelay1 = false;
bool kondisiRelay2 = false;

// ==================== VARIABEL MENU WIFI ====================
String statusWiFiIP = "Belum Terhubung";
String daftarWiFi[8];       // Maksimal menyimpan 8 jaringan hasil scan untuk LCD
int jumlahWiFi = 0;
int indeksWiFi = 0;
bool sedangTampilSetup = false;

Tombol btn1 = {tombol1, false, false, 0};
Tombol btn2 = {tombol2, false, false, 0};
Tombol btn3 = {tombol3, false, false, 0};
const unsigned long debounceDelay = 20;

// ==================== FUNGSI EEPROM ====================
void muatKalibrasiDariEEPROM() {
  float tempPH, tempTDS, tempSuhu;
  EEPROM.get(ADDR_PH, tempPH);
  EEPROM.get(ADDR_TDS, tempTDS);
  EEPROM.get(ADDR_SUHU, tempSuhu);

  if (!isnan(tempPH) && tempPH >= MIN_PH && tempPH <= MAX_PH) offsetKalibrasiPH = tempPH;
  else { offsetKalibrasiPH = 0.00; EEPROM.put(ADDR_PH, offsetKalibrasiPH); }

  if (!isnan(tempTDS) && tempTDS >= MIN_TDS && tempTDS <= MAX_TDS) faktorKalibrasiTDS = tempTDS;
  else { faktorKalibrasiTDS = 1.00; EEPROM.put(ADDR_TDS, faktorKalibrasiTDS); }

  if (!isnan(tempSuhu) && tempSuhu >= MIN_SUHU && tempSuhu <= MAX_SUHU) offsetKalibrasiSuhu = tempSuhu;
  else { offsetKalibrasiSuhu = 0.0; EEPROM.put(ADDR_SUHU, offsetKalibrasiSuhu); }
}

void simpanKalibrasiKeEEPROM(int mode) {
  if (mode == 1) EEPROM.put(ADDR_PH, offsetKalibrasiPH);
  else if (mode == 2) EEPROM.put(ADDR_TDS, faktorKalibrasiTDS);
  else if (mode == 3) EEPROM.put(ADDR_SUHU, offsetKalibrasiSuhu);
}

// ==================== DEBOUNCE TOMBOL ====================
bool cekTombolDitekan(Tombol &btn) {
  int bacaMentah = digitalRead(btn.pin);
  bool sedangDitekan = TOMBOL_ACTIVE_HIGH ? (bacaMentah == HIGH) : (bacaMentah == LOW);
  unsigned long sekarang = millis();

  if (sedangDitekan != btn.bacaanTerakhir) {
    btn.waktuUbah = sekarang;
    btn.bacaanTerakhir = sedangDitekan;
  }

  if ((sekarang - btn.waktuUbah) >= debounceDelay) {
    if (sedangDitekan != btn.statusStabil) {
      btn.statusStabil = sedangDitekan;
      if (btn.statusStabil == true) return true;
    }
  }
  return false;
}

// ==================== FUNGSI LCD & RELAY ====================
void updateLCD(String baris1, String baris2) {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print(baris1.substring(0, 16));
  lcd.setCursor(0, 1);
  lcd.print(baris2.substring(0, 16));
}

void kirimKeESP8266(int mode, String namaSensor, float nilai, float kalibrasi) {
  String paket = "DATA," + String(mode) + "," + namaSensor + "," + String(nilai, 2) + "," + String(kalibrasi, 2);
  Serial.println(paket);
}

void tulisRelay(int pin, bool nyala) {
  digitalWrite(pin, RELAY_ACTIVE_HIGH ? (nyala ? HIGH : LOW) : (nyala ? LOW : HIGH));
}

void terapkanStatusRelay() {
  tulisRelay(relay1, kondisiRelay1);
  tulisRelay(relay2, kondisiRelay2);
}

void tampilkanMenuWiFi() {
  if (jumlahWiFi > 0) {
    updateLCD("WiFi " + String(indeksWiFi + 1) + "/" + String(jumlahWiFi) + " (+/-/AP)", daftarWiFi[indeksWiFi]);
  } else {
    updateLCD("MENU WIFI (SCAN)", "B2:Scan B3:Setup");
  }
}

void bacaSensorAktifSekarang() {
  if (pilihanMode == 1) bacaSensorPH();
  else if (pilihanMode == 2) bacaSensorTDS();
  else if (pilihanMode == 3) bacaSensorSuhu();
  waktuBacaSensor = millis();
}

void setModeSistem(int modeBaru) {
  if (modeBaru < 0 || modeBaru > 4) return;
  pilihanMode = modeBaru;
  sedangTampilSetup = false;

  kondisiRelay1 = (pilihanMode == 1);
  kondisiRelay2 = (pilihanMode == 2);
  terapkanStatusRelay();

  if (pilihanMode == 0) {
    kirimKeESP8266(0, "OFF", 0.0, 0.0);
    updateLCD("MODE: STANDBY", "IP:" + statusWiFiIP);
  } else if (pilihanMode == 3) {
    updateLCD("MODE: SUHU", "Membaca MAX6675.");
    waktuBacaSensor = millis() - (intervalBaca - 250);
  } else if (pilihanMode == 4) {
    tampilkanMenuWiFi();
  } else {
    bacaSensorAktifSekarang();
  }
}

void pilihModeBergantian() {
  int nextMode = pilihanMode + 1;
  if (nextMode > 4) nextMode = 0;
  setModeSistem(nextMode);
}

void ubahKalibrasiAtauMenuWiFi(int arah) {
  // Jika sedang di Mode 4 (Menu WiFi)
  if (pilihanMode == 4) {
    if (jumlahWiFi == 0) {
      if (arah > 0) {
        updateLCD("Scanning WiFi...", "Mohon Tunggu...");
        Serial.println("WIFI:SCAN");
      } else {
        updateLCD("Membuka Setup...", "Tunggu IP AP...");
        Serial.println("WIFI:AP");
      }
    } else {
      if (arah > 0) {
        indeksWiFi++;
        if (indeksWiFi >= jumlahWiFi) indeksWiFi = 0;
        tampilkanMenuWiFi();
      } else {
        // Saat daftar WiFi tampil, tekan Tombol 3 untuk membuka Setup AP di Browser
        updateLCD("Membuka Setup...", "Tunggu IP AP...");
        Serial.println("WIFI:AP");
      }
    }
    return;
  }

  // Jika sedang di Mode 0 (Standby)
  if (pilihanMode == 0) {
    if (arah > 0) {
      // Pintasan: Tombol 2 saat standby langsung scan WiFi
      pilihanMode = 4;
      jumlahWiFi = 0;
      updateLCD("Scanning WiFi...", "Mohon Tunggu...");
      Serial.println("WIFI:SCAN");
    } else {
      // Pintasan: Tombol 3 saat standby langsung buka Portal Setup IP
      updateLCD("Membuka Setup...", "Tunggu IP AP...");
      Serial.println("WIFI:AP");
    }
    return;
  }

  // Mode 1, 2, 3: Kalibrasi Sensor
  if (pilihanMode == 1) {
    offsetKalibrasiPH = constrain(offsetKalibrasiPH + (arah * STEP_PH), MIN_PH, MAX_PH);
    simpanKalibrasiKeEEPROM(1);
    bacaSensorPH();
  } else if (pilihanMode == 2) {
    faktorKalibrasiTDS = constrain(faktorKalibrasiTDS + (arah * STEP_TDS), MIN_TDS, MAX_TDS);
    simpanKalibrasiKeEEPROM(2);
    bacaSensorTDS();
  } else if (pilihanMode == 3) {
    offsetKalibrasiSuhu = constrain(offsetKalibrasiSuhu + (arah * STEP_SUHU), MIN_SUHU, MAX_SUHU);
    simpanKalibrasiKeEEPROM(3);
    bacaSensorSuhu();
  }
  waktuBacaSensor = millis();
}

void cekPerintahESP8266() {
  if (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();
    if (cmd.length() == 0) return;

    // 1. Info IP Setup (Mode Access Point untuk buka di browser)
    if (cmd.startsWith("AP:")) {
      String ipAP = cmd.substring(3);
      sedangTampilSetup = true;
      updateLCD("SetupWiFi:Sensor", "IP:" + ipAP);
    }
    // 2. Info WiFi sudah terhubung
    else if (cmd.startsWith("WIFI_OK:")) {
      statusWiFiIP = cmd.substring(8);
      sedangTampilSetup = false;
      updateLCD("WiFi Terhubung!", statusWiFiIP);
      delay(1500);
      if (pilihanMode == 0) updateLCD("MODE: STANDBY", "IP:" + statusWiFiIP);
    }
    // 3. Menerima daftar hasil Scan WiFi dari ESP8266
    else if (cmd == "SCAN_START") {
      jumlahWiFi = 0;
      indeksWiFi = 0;
    }
    else if (cmd.startsWith("SSID:")) {
      if (jumlahWiFi < 8) {
        daftarWiFi[jumlahWiFi] = cmd.substring(5);
        jumlahWiFi++;
      }
    }
    else if (cmd == "SCAN_DONE") {
      if (jumlahWiFi == 0) {
        updateLCD("WiFi Tdk Ada!", "B3:Buka Setup AP");
      } else {
        pilihanMode = 4;
        tampilkanMenuWiFi();
      }
    }
    // 4. Perintah Kontrol dari Firebase
    else if (cmd.startsWith("MODE:")) {
      setModeSistem(cmd.substring(5).toInt());
    } else if (cmd == "KAL:UP") {
      ubahKalibrasiAtauMenuWiFi(+1);
    } else if (cmd == "KAL:DOWN") {
      ubahKalibrasiAtauMenuWiFi(-1);
    } else if (cmd.startsWith("SET_PH:")) {
      offsetKalibrasiPH = constrain(cmd.substring(7).toFloat(), MIN_PH, MAX_PH);
      simpanKalibrasiKeEEPROM(1);
      if (pilihanMode == 1) bacaSensorPH();
    } else if (cmd.startsWith("SET_TDS:")) {
      faktorKalibrasiTDS = constrain(cmd.substring(8).toFloat(), MIN_TDS, MAX_TDS);
      simpanKalibrasiKeEEPROM(2);
      if (pilihanMode == 2) bacaSensorTDS();
    } else if (cmd.startsWith("SET_SUHU:")) {
      offsetKalibrasiSuhu = constrain(cmd.substring(9).toFloat(), MIN_SUHU, MAX_SUHU);
      simpanKalibrasiKeEEPROM(3);
      if (pilihanMode == 3) bacaSensorSuhu();
    }
  }
}

void bacaSensorPH() {
  float tegangan = analogRead(pinPH) * (VREF / 1024.0);
  float nilaiPH = constrain((3.5 * tegangan) + offsetKalibrasiPH, 0.0, 14.0);
  kirimKeESP8266(1, "PH", nilaiPH, offsetKalibrasiPH);
  String tanda = (offsetKalibrasiPH >= 0) ? "+" : "";
  updateLCD("pH Air  : " + String(nilaiPH, 2), "Offset  : " + tanda + String(offsetKalibrasiPH, 2));
}

void bacaSensorTDS() {
  float tegangan = analogRead(pinTDS) * (VREF / 1024.0);
  float teganganKompensasi = tegangan / (1.0 + 0.02 * (suhuAirTerakhir - 25.0));
  float nilaiTDS = ((133.42 * pow(teganganKompensasi, 3) - 255.86 * pow(teganganKompensasi, 2) + 857.39 * teganganKompensasi) * 0.5) * faktorKalibrasiTDS;
  if (nilaiTDS < 0) nilaiTDS = 0;
  kirimKeESP8266(2, "TDS", nilaiTDS, faktorKalibrasiTDS);
  updateLCD("TDS : " + String(nilaiTDS, 0) + " ppm", "Faktor  : x" + String(faktorKalibrasiTDS, 2));
}

void bacaSensorSuhu() {
  float suhuMentah = thermocouple.readCelsius();
  if (isnan(suhuMentah)) {
    Serial.println("ERROR,3,SUHU,NAN,0");
    updateLCD("Suhu Air: ERROR", "Cek Sensor MAX!");
    return;
  }
  suhuAirTerakhir = suhuMentah + offsetKalibrasiSuhu;
  kirimKeESP8266(3, "SUHU", suhuAirTerakhir, offsetKalibrasiSuhu);
  String tanda = (offsetKalibrasiSuhu >= 0) ? "+" : "";
  updateLCD("Suhu: " + String(suhuAirTerakhir, 1) + " " + (char)223 + "C", "Offset  : " + tanda + String(offsetKalibrasiSuhu, 1));
}

void setup() {
  Serial.begin(9600);
  Serial.setTimeout(10);

  lcd.init();
  lcd.backlight();
  updateLCD("Sistem Sensor", "Muat EEPROM...");
  muatKalibrasiDariEEPROM();

  pinMode(tombol1, INPUT_PULLUP);
  pinMode(tombol2, INPUT_PULLUP);
  pinMode(tombol3, INPUT_PULLUP);
  pinMode(pinPH, INPUT);
  pinMode(pinTDS, INPUT);
  pinMode(relay1, OUTPUT);
  pinMode(relay2, OUTPUT);

  terapkanStatusRelay();
  delay(1000);
  updateLCD("MODE: STANDBY", "Cek Koneksi WiFi");
}

void loop() {
  cekPerintahESP8266();

  if (cekTombolDitekan(btn1)) pilihModeBergantian();
  if (cekTombolDitekan(btn2)) ubahKalibrasiAtauMenuWiFi(+1);
  if (cekTombolDitekan(btn3)) ubahKalibrasiAtauMenuWiFi(-1);

  if (!sedangTampilSetup && pilihanMode >= 1 && pilihanMode <= 3 && (millis() - waktuBacaSensor >= intervalBaca)) {
    bacaSensorAktifSekarang();
  }
}
