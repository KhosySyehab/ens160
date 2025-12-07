/*
 * PROYEK: MONITOR UDARA PRO - NON-BLOCKING
 * Fitur: Millis Timer, UI Dashboard Split, Auto-Recovery
 * Hardware: ESP32, ENS160+AHT21, SSD1306, LED RGB
 * PENTING: Pastikan Pin CS Sensor terhubung ke 3V3!
 */

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <ScioSense_ENS160.h>
#include <Adafruit_AHTX0.h>

// --- KONFIGURASI TIMER (OPTIMALISASI) ---
unsigned long previousMillis = 0;
const long interval = 2000; // Baca sensor setiap 2000ms (2 detik)

// --- KONFIGURASI LAYAR ---
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

// --- SENSOR ---
ScioSense_ENS160 ens160(0x53);
Adafruit_AHTX0 aht;

// --- PIN LED ---
#define LED_RED   15
#define LED_GREEN 2
#define LED_BLUE  4

// Status Koneksi
bool ahtConnected = false;
bool ensConnected = false;

void setup() {
  Serial.begin(115200);
  
  // 1. I2C Init
  Wire.begin(21, 22);
  
  // 2. Init OLED
  if(!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println(F("OLED ERROR"));
  }
  display.clearDisplay();
  
  // Intro Screen
  display.setTextColor(WHITE);
  display.setTextSize(1);
  display.setCursor(15, 20);
  display.println("SYSTEM STARTUP");
  display.setCursor(15, 35);
  display.println("Optimizing...");
  display.display();

  // 3. Init LED
  pinMode(LED_RED, OUTPUT);
  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_BLUE, OUTPUT);

  // 4. Coba Koneksi Sensor Awal
  connectSensors();
  
  delay(1000); // Jeda satu kali saja saat booting
}

void connectSensors() {
  // Coba hubungkan ulang jika putus
  if (!ahtConnected) {
    if (aht.begin()) {
      ahtConnected = true;
      Serial.println("AHT21: CONNECTED");
    }
  }

  if (!ensConnected) {
    if (ens160.begin()) {
      ensConnected = true;
      ens160.setMode(ENS160_OPMODE_STD);
      Serial.println("ENS160: CONNECTED");
    }
  }
}

void loop() {
  // --- LOGIKA NON-BLOCKING (MILLIS) ---
  // Kode di bawah ini berjalan terus menerus tanpa henti.
  // Tapi pembacaan sensor hanya terjadi jika waktu sudah lewat 2 detik.
  
  unsigned long currentMillis = millis();

  if (currentMillis - previousMillis >= interval) {
    // Simpan waktu terakhir eksekusi
    previousMillis = currentMillis;

    // 1. Cek Koneksi (Auto-Heal)
    if (!ahtConnected || !ensConnected) {
      connectSensors();
    }

    // 2. Variabel Data
    float t = 0.0, h = 0.0;
    uint8_t aqi = 0;
    uint16_t tvoc = 0, eco2 = 0;

    // 3. Baca AHT21
    if (ahtConnected) {
      sensors_event_t humidity, temp;
      aht.getEvent(&humidity, &temp);
      t = temp.temperature;
      h = humidity.relative_humidity;
    }

    // 4. Baca ENS160
    if (ensConnected) {
      // Kirim data suhu untuk kompensasi presisi
      if (ahtConnected) ens160.set_envdata(t, h);
      
      if (ens160.available()) {
        ens160.measure(true);
        ens160.measureRaw(true);
        aqi = ens160.getAQI();
        tvoc = ens160.getTVOC();
        eco2 = ens160.geteCO2();
      }
    }

    // 5. Update Output (Layar & LED)
    updateDashboard(t, h, aqi, tvoc, eco2);
    updateLED(aqi);
    
    // Debug Serial
    Serial.printf("T:%.1f H:%.0f | AQI:%d VOC:%d\n", t, h, aqi, tvoc);
  }
}

// --- TAMPILAN DASHBOARD YANG DIPERBARUI ---
void updateDashboard(float t, float h, uint8_t aqi, uint16_t tvoc, uint16_t eco2) {
  display.clearDisplay();

  // A. HEADER BAR (Blok Putih)
  display.fillRect(0, 0, 128, 11, WHITE);
  display.setTextColor(BLACK, WHITE); // Teks Hitam
  display.setTextSize(1);
  display.setCursor(2, 2);
  
  if (!ensConnected) display.print("SENSOR DISCONNECTED");
  else display.print("AIR MONITOR PRO");

  // B. BAGIAN KIRI (AQI BESAR)
  display.setTextColor(WHITE); // Balik ke Putih
  
  display.setCursor(2, 16);
  display.setTextSize(1);
  display.println("AQI IDX"); // Label

  display.setCursor(2, 28);
  display.setTextSize(3);     // Angka Jumbo
  display.print(aqi);

  // C. GARIS PEMISAH VERTIKAL
  display.drawLine(52, 12, 52, 64, WHITE);

  // D. BAGIAN KANAN (DATA DETAIL)
  int xPos = 56; // Posisi X kolom kanan
  display.setTextSize(1);

  // Suhu
  display.setCursor(xPos, 16);
  display.print("T : "); display.print(t, 1); display.print("C");
  
  // Lembap
  display.setCursor(xPos, 26);
  display.print("H : "); display.print(h, 0); display.print("%");
  
  // TVOC
  display.setCursor(xPos, 36);
  display.print("VOC: "); display.print(tvoc);
  
  // CO2
  display.setCursor(xPos, 46);
  display.print("CO2: "); display.print(eco2);

  // E. STATUS BAR BAWAH (Kanan Bawah)
  display.setCursor(xPos, 56);
  
  if (!ensConnected) display.print("NO DATA");
  else if (aqi == 1) display.print("EXCELLENT");
  else if (aqi == 2) display.print("GOOD");
  else if (aqi == 3) display.print("MODERATE");
  else if (aqi == 4) display.print("POOR");
  else display.print("HAZARD!");

  display.display();
}

void updateLED(uint8_t aqi) {
  // Reset LED
  digitalWrite(LED_RED, LOW);
  digitalWrite(LED_GREEN, LOW);
  digitalWrite(LED_BLUE, LOW);

  if (!ensConnected || aqi == 0) {
    // Mode Standby/Error: Nyala Biru Redup (Tanpa Kedip agar tidak delay)
    digitalWrite(LED_BLUE, HIGH); 
  } else if (aqi <= 2) {
    digitalWrite(LED_GREEN, HIGH); // Hijau (Aman)
  } else if (aqi == 3) {
    digitalWrite(LED_RED, HIGH);   // Kuning (Merah+Hijau)
    digitalWrite(LED_GREEN, HIGH);
  } else {
    digitalWrite(LED_RED, HIGH);   // Merah (Bahaya)
  }
}