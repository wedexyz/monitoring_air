 #include <ESP8266WiFi.h>
#include <WiFiManager.h>          // Wajib install library WiFiManager by tzapu
#include <Firebase_ESP_Client.h>

#include "addons/TokenHelper.h"
#include "addons/RTDBHelper.h"

// ================= KONFIGURASI FIREBASE =================
#define API_KEY       "AIzaSyAhopUXfUnSNw8O2R3NT9w0Z9SeO7ox58A"
#define DATABASE_URL  "https://kknbanyuwangi2023-default-rtdb.firebaseio.com/"

#define USER_EMAIL    "esp8266@alat.com"
#define USER_PASSWORD "123456"

FirebaseData fbdo;
FirebaseAuth auth;
FirebaseConfig config;
WiFiManager wm;

// Penampung data valid terbaru dari Arduino Nano
int modeTerbaru      = 0;
String sensorTerbaru = "OFF";
float nilaiTerbaru   = 0.0;
float kalTerbaru     = 0.0;
bool adaDataBaru     = false;

unsigned long waktuKirimTerakhir      = 0;
unsigned long waktuCekKontrolTerakhir = 0;

int modeFirebaseTerakhir = -1;
float setKalPHTerakhir   = -999;
float setKalTDSTerakhir  = -999;
float setKalSuhuTerakhir = -999;

// Callback: dijalankan otomatis saat ESP8266 masuk mode Setup Access Point
void configModeCallback(WiFiManager *myWiFiManager) {
  Serial.println("AP:" + WiFi.softAPIP().toString()); // Kirim IP 192.168.4.1 ke LCD Nano
  Serial1.println("Mode AP aktif! Buka browser: " + WiFi.softAPIP().toString());
}

void scanJaringanWiFi() {
  Serial.println("SCAN_START");
  int n = WiFi.scanNetworks();
  if (n > 8) n = 8; // Batasi maksimal 8 agar memori Nano tetap ringan
  for (int i = 0; i < n; i++) {
    Serial.println("SSID:" + WiFi.SSID(i));
    delay(30);
  }
  Serial.println("SCAN_DONE");
  WiFi.scanDelete();
}

void bukaPortalSetup() {
  Serial.println("AP:192.168.4.1");
  wm.setConfigPortalTimeout(180); // Timeout 3 menit jika tidak disetting
  if (!wm.startConfigPortal("Setup-SensorAir")) {
    Serial1.println("Gagal/Timeout setup WiFi, restart...");
    delay(1000);
    ESP.restart();
  }
  // Jika berhasil menyimpan WiFi baru
  Serial.println("WIFI_OK:" + WiFi.localIP().toString());
}

void setup() {
  Serial.begin(9600);
  Serial.setTimeout(30);
  Serial1.begin(115200);

  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, HIGH);

  // 1. Konfigurasi WiFiManager (Otomatis simpan WiFi yang terakhir aktif)
  wm.setAPCallback(configModeCallback);
  wm.setConfigPortalTimeout(180);

  // Coba sambung ke WiFi tersimpan. Jika gagal, otomatis buat hotspot "Setup-SensorAir"
  bool res = wm.autoConnect("Setup-SensorAir");

  if (!res) {
    Serial1.println("Gagal terhubung WiFi, restart...");
    delay(1000);
    ESP.restart();
  } else {
    Serial1.println("WiFi Terhubung! IP: " + WiFi.localIP().toString());
    Serial.println("WIFI_OK:" + WiFi.localIP().toString());
  }

  // 2. Konfigurasi Firebase
  config.api_key = API_KEY;
  config.database_url = DATABASE_URL;
  auth.user.email = USER_EMAIL;
  auth.user.password = USER_PASSWORD;

  fbdo.setBSSLBufferSize(1024, 1024);
  fbdo.setResponseSize(1024);

  config.token_status_callback = tokenStatusCallback;
  Firebase.begin(&config, &auth);
  Firebase.reconnectWiFi(true);
}

void loop() {
  bacaDataDariNano();

  if (Firebase.ready() && adaDataBaru && (millis() - waktuKirimTerakhir >= 2000)) {
    waktuKirimTerakhir = millis();
    adaDataBaru = false;
    kirimDataKeFirebase(modeTerbaru, sensorTerbaru, nilaiTerbaru, kalTerbaru);
  }

  if (Firebase.ready() && (millis() - waktuCekKontrolTerakhir >= 2500)) {
    waktuCekKontrolTerakhir = millis();
    cekKontrolDariFirebase();
  }
}

void bacaDataDariNano() {
  while (Serial.available() > 0) {
    String dataMasuk = Serial.readStringUntil('\n');
    dataMasuk.trim();

    if (dataMasuk == "WIFI:SCAN") {
      scanJaringanWiFi();
    } 
    else if (dataMasuk == "WIFI:AP") {
      bukaPortalSetup();
    }
    else if (dataMasuk.startsWith("DATA,")) {
      int k1 = dataMasuk.indexOf(',');
      int k2 = dataMasuk.indexOf(',', k1 + 1);
      int k3 = dataMasuk.indexOf(',', k2 + 1);
      int k4 = dataMasuk.indexOf(',', k3 + 1);

      if (k1 > 0 && k2 > 0 && k3 > 0 && k4 > 0) {
        modeTerbaru   = dataMasuk.substring(k1 + 1, k2).toInt();
        sensorTerbaru = dataMasuk.substring(k2 + 1, k3);
        nilaiTerbaru  = dataMasuk.substring(k3 + 1, k4).toFloat();
        kalTerbaru    = dataMasuk.substring(k4 + 1).toFloat();
        adaDataBaru   = true;
      }
    }
  }
}

void kirimDataKeFirebase(int mode, String sensor, float nilai, float kal) {
  FirebaseJson rootJson;
  rootJson.set("terkini/mode", mode);
  rootJson.set("terkini/sensor", sensor);
  rootJson.set("terkini/nilai", nilai);
  rootJson.set("terkini/kalibrasi", kal);

  if (sensor == "PH" || sensor == "TDS" || sensor == "SUHU") {
    rootJson.set(sensor + "/nilai", nilai);
    rootJson.set(sensor + "/kalibrasi", kal);
  }

  if (Firebase.RTDB.updateNode(&fbdo, "/monitoring", &rootJson)) {
    digitalWrite(LED_BUILTIN, LOW);
    delay(40);
    digitalWrite(LED_BUILTIN, HIGH);
  } else {
    adaDataBaru = true;
  }
}

void cekKontrolDariFirebase() {
  if (Firebase.RTDB.getJSON(&fbdo, "/kontrol")) {
    FirebaseJson &json = fbdo.jsonObject();
    FirebaseJsonData result;

    if (json.get(result, "mode") && result.success) {
      int modeBaru = result.intValue;
      if (modeBaru != modeFirebaseTerakhir && modeBaru >= 0 && modeBaru <= 3) {
        modeFirebaseTerakhir = modeBaru;
        Serial.println("MODE:" + String(modeBaru));
      }
    }
    if (json.get(result, "kal_ph") && result.success) {
      float valPH = result.floatValue;
      if (abs(valPH - setKalPHTerakhir) > 0.001) {
        setKalPHTerakhir = valPH;
        Serial.println("SET_PH:" + String(valPH, 2));
      }
    }
    if (json.get(result, "kal_tds") && result.success) {
      float valTDS = result.floatValue;
      if (abs(valTDS - setKalTDSTerakhir) > 0.001) {
        setKalTDSTerakhir = valTDS;
        Serial.println("SET_TDS:" + String(valTDS, 2));
      }
    }
    if (json.get(result, "kal_suhu") && result.success) {
      float valSuhu = result.floatValue;
      if (abs(valSuhu - setKalSuhuTerakhir) > 0.001) {
        setKalSuhuTerakhir = valSuhu;
        Serial.println("SET_SUHU:" + String(valSuhu, 2));
      }
    }
  }
}
