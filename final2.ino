/*
 * PROYEK: MONITOR UDARA - UI DASHBOARD RAPI
 * Fix: Tampilan OLED terpotong & Layout Split Screen
 */

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <ScioSense_ENS160.h>
#include <Adafruit_AHTX0.h>

// --- KONFIGURASI LAYAR ---
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

// --- SENSOR ---
ScioSense_ENS160 ens160(0x53);
Adafruit_AHTX0 aht;

// --- LED PINS ---
#define LED_RED   15
#define LED_GREEN 2
#define LED_BLUE  4

// Status Global
bool ahtConnected = false;
bool ensConnected = false;

void setup() {
  Serial.begin(115200);
  
  // 1. I2C Init (Kecepatan Standar agar OLED stabil)
  Wire.begin(21, 22);
  
  // 2. Init OLED
  if(!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println(F("OLED GAGAL"));
  }
  
  // Hapus buffer & putar layar jika terbalik (opsional)
  display.clearDisplay();
  // display.setRotation(2); // Uncomment jika layar terbalik 180 derajat
  
  // Tampilan Awal
  display.setTextColor(WHITE);
  display.setTextSize(1);
  display.setCursor(10, 25);
  display.println("Loading Sensor...");
  display.display();

  // 3. Init LED
  pinMode(LED_RED, OUTPUT);
  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_BLUE, OUTPUT);

  // 4. Init Sensor (Dengan Logika Retry)
  connectSensors();
}

void connectSensors() {
  // Coba AHT21
  if (aht.begin()) {
    ahtConnected = true;
    Serial.println("AHT21 OK");
  } else {
    Serial.println("AHT21 FAIL");
  }

  // Coba ENS160
  if (ens160.begin()) {
    ensConnected = true;
    ens160.setMode(ENS160_OPMODE_STD);
    Serial.println("ENS160 OK");
  } else {
    Serial.println("ENS160 FAIL");
  }
}

void loop() {
  // Auto-Reconnect jika sensor putus di tengah jalan
  if (!ahtConnected || !ensConnected) {
    connectSensors();
  }

  // --- DATA VARIABEL ---
  float t = 0.0, h = 0.0;
  uint8_t aqi = 0;
  uint16_t tvoc = 0, eco2 = 0;

  // --- BACA SENSOR ---
  if (ahtConnected) {
    sensors_event_t humidity, temp;
    aht.getEvent(&humidity, &temp);
    t = temp.temperature;
    h = humidity.relative_humidity;
  }

  if (ensConnected) {
    if (ahtConnected) ens160.set_envdata(t, h); // Kompensasi
    
    if (ens160.available()) {
      ens160.measure(true);
      ens160.measureRaw(true);
      aqi = ens160.getAQI();
      tvoc = ens160.getTVOC();
      eco2 = ens160.geteCO2();
    }
  }

  // --- LOG SERIAL (DEBUG) ---
  Serial.printf("AQI:%d | TVOC:%d | T:%.1f \n", aqi, tvoc, t);

  // --- UPDATE OLED & LED ---
  updateDashboard(t, h, aqi, tvoc, eco2);
  updateLED(aqi);

  delay(2000); // Refresh tiap 2 detik
}

// ==========================================
// BAGIAN INI YANG MEMPERBAIKI TAMPILAN (UI)
// ==========================================
void updateDashboard(float t, float h, uint8_t aqi, uint16_t tvoc, uint16_t eco2) {
  display.clearDisplay();

  // --- 1. HEADER BAR (Putih Blok) ---
  display.fillRect(0, 0, 128, 12, WHITE); // Blok Putih di atas
  display.setTextColor(BLACK, WHITE);     // Teks Hitam di latar Putih
  display.setTextSize(1);
  display.setCursor(2, 2);                // Margin kiri 2px
  
  if (!ahtConnected && !ensConnected) {
    display.print("SENSOR ERROR (CS?)");
  } else {
    display.print("AIR QUALITY MONITOR");   // Judul Kecil
  }

  // --- 2. LAYOUT KIRI: ANGKA AQI BESAR ---
  display.setTextColor(WHITE);            // Kembali ke teks putih
  
  // Label AQI Kecil
  display.setCursor(2, 18);
  display.setTextSize(1);
  display.println("IDX AQI");

  // Angka AQI Besar
  display.setCursor(2, 30);
  display.setTextSize(3); // Font Paling Besar
  display.print(aqi);

  // --- 3. GARIS PEMISAH VERTIKAL ---
  display.drawLine(50, 14, 50, 64, WHITE); 

  // --- 4. LAYOUT KANAN: DATA DETAIL (Kecil & Rapi) ---
  int col2 = 54; // Kolom kanan dimulai dari pixel ke-54
  
  display.setTextSize(1); // Font Terkecil (6x8 pixel)
  
  // Baris 1: Suhu
  display.setCursor(col2, 18);
  display.print("T : "); display.print(t, 1); display.print(" C");

  // Baris 2: Lembap
  display.setCursor(col2, 28);
  display.print("H : "); display.print(h, 0); display.print(" %");

  // Baris 3: TVOC (Disingkat VOC agar muat)
  display.setCursor(col2, 38);
  display.print("VOC: "); display.print(tvoc); display.print(" ppb");

  // Baris 4: eCO2 (Disingkat CO2)
  display.setCursor(col2, 48);
  display.print("CO2: "); display.print(eco2); 
  
  // --- 5. STATUS BAR BAWAH (Kondisi Udara) ---
  // Logika posisi teks status
  display.setCursor(col2, 57); // Paling bawah kanan
  if (!ensConnected) display.print("NO DATA");
  else if (aqi == 1) display.print("EXCELLENT"); // Bersih banget
  else if (aqi == 2) display.print("GOOD");      // Baik
  else if (aqi == 3) display.print("MODERATE");  // Sedang
  else if (aqi == 4) display.print("POOR!");     // Buruk
  else display.print("BAD!!");                   // Bahaya

  display.display();
}

void updateLED(uint8_t aqi) {
  // Matikan semua
  digitalWrite(LED_RED, LOW);
  digitalWrite(LED_GREEN, LOW);
  digitalWrite(LED_BLUE, LOW);

  if (aqi == 0) {
    // Kedip Biru (Warming Up / Error)
    digitalWrite(LED_BLUE, HIGH); delay(100); digitalWrite(LED_BLUE, LOW);
  } else if (aqi <= 2) {
    digitalWrite(LED_GREEN, HIGH);
  } else if (aqi == 3) {
    digitalWrite(LED_RED, HIGH); digitalWrite(LED_GREEN, HIGH); // Kuning
  } else {
    digitalWrite(LED_RED, HIGH);
  }
}