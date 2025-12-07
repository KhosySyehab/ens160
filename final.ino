/*
 * FINAL FIX: SH1106 DISPLAY + SLOW I2C
 * Target: Memperbaiki layar terpotong & sensor gagal handshake
 */

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h> // LIBRARY BARU (Wajib Install)
#include <ScioSense_ENS160.h>
#include <Adafruit_AHTX0.h>

// --- KONFIGURASI LAYAR SH1106 ---
// Jika compile error, pastikan sudah install "Adafruit SH110X"
#define i2c_Address 0x3C 
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1   
Adafruit_SH1106G display = Adafruit_SH1106G(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

ScioSense_ENS160 ens160(0x53);
Adafruit_AHTX0 aht;

// Pin LED
#define LED_RED   15
#define LED_GREEN 2
#define LED_BLUE  4

bool statusAHT = false;
bool statusENS = false;

void setup() {
  Serial.begin(115200);
  while (!Serial) delay(10);
  
  // 1. SET I2C KECEPATAN RENDAH (Agar Sensor Stabil)
  // Default ESP32 itu 100000 atau 400000. Kita turunkan ke 50000.
  Wire.begin(21, 22);
  Wire.setClock(50000); 

  delay(2000); // Tunggu listrik stabil

  Serial.println("\n=== SYSTEM RESTART (SLOW MODE) ===");

  // 2. INIT LAYAR (SH1106)
  Serial.print("Init OLED SH1106... ");
  if(!display.begin(i2c_Address, true)) { // true = reset
    Serial.println("FAILED");
  } else {
    Serial.println("OK");
    display.clearDisplay();
    display.setTextColor(SH110X_WHITE);
    display.setTextSize(1);
    display.setCursor(0,0);
    display.println("BOOTING (SLOW I2C)...");
    display.display();
  }

  // 3. INIT AHT21 (Coba 3x)
  Serial.print("Init AHT21... ");
  for(int i=0; i<3; i++) {
    if(aht.begin()) {
      statusAHT = true;
      break;
    }
    delay(200);
  }
  if(statusAHT) Serial.println("OK");
  else Serial.println("FAILED (Suhu Mati)");

  // 4. INIT ENS160 (Coba 3x)
  Serial.print("Init ENS160... ");
  for(int i=0; i<3; i++) {
    if(ens160.begin()) {
      statusENS = true;
      break;
    }
    delay(200);
  }
  
  if(statusENS) {
    Serial.println("OK");
    ens160.setMode(ENS160_OPMODE_STD);
  } else {
    Serial.println("FAILED (Gas Mati)");
  }

  // 5. LED
  pinMode(LED_RED, OUTPUT);
  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_BLUE, OUTPUT);
  
  display.setCursor(0, 15);
  if(statusENS) display.println("Sensors: CONNECTED");
  else display.println("Sensors: ERROR");
  display.display();
  delay(1000);
}

void loop() {
  float t = 25.0; 
  float h = 50.0;
  uint8_t aqi = 0;
  uint16_t tvoc = 0;
  uint16_t eco2 = 0;

  // BACA SENSOR
  if (statusAHT) {
    sensors_event_t humidity, temp;
    aht.getEvent(&humidity, &temp);
    t = temp.temperature;
    h = humidity.relative_humidity;
  }

  if (statusENS) {
    if(statusAHT) ens160.set_envdata(t, h);
    
    if (ens160.available()) {
      ens160.measure(true);
      ens160.measureRaw(true);
      aqi = ens160.getAQI();
      tvoc = ens160.getTVOC();
      eco2 = ens160.geteCO2();
    }
  }

  // TAMPILKAN LOG
  Serial.print("AQI: "); Serial.print(aqi);
  Serial.print(" | TVOC: "); Serial.print(tvoc);
  Serial.print(" | T: "); Serial.println(t);

  // UPDATE OLED
  display.clearDisplay();
  
  // Header
  display.setCursor(0, 0);
  display.print("T:"); display.print(t, 1); 
  display.print(" H:"); display.print(h, 0); display.print("%");
  
  // Garis
  display.drawLine(0, 10, 128, 10, SH110X_WHITE);

  // Data
  display.setCursor(0, 15);
  display.setTextSize(2);
  display.print("AQI: "); display.println(aqi);

  display.setTextSize(1);
  display.setCursor(0, 35);
  display.print("TVOC: "); display.print(tvoc);
  display.setCursor(0, 45);
  display.print("eCO2: "); display.print(eco2);

  // Status
  display.fillRect(0, 56, 128, 8, SH110X_WHITE);
  display.setTextColor(SH110X_BLACK, SH110X_WHITE);
  display.setCursor(2, 56);
  if (aqi == 0) display.print("WARMING UP...");
  else if (aqi <= 2) display.print("STATUS: AMAN");
  else display.print("STATUS: BAHAYA");
  
  display.setTextColor(SH110X_WHITE);
  display.display();

  // LED LOGIC
  setRGB(0,0,0); // Reset
  if (aqi == 0) {
    // Kedip Biru (Tanda sensor hidup tapi data 0)
    setRGB(0,0,1); delay(100); setRGB(0,0,0);
  } else if (aqi <= 2) {
    setRGB(0,1,0); // Hijau
  } else if (aqi == 3) {
    setRGB(1,1,0); // Kuning
  } else {
    setRGB(1,0,0); // Merah
  }

  delay(2000);
}

void setRGB(bool r, bool g, bool b) {
  digitalWrite(LED_RED, r ? HIGH : LOW);
  digitalWrite(LED_GREEN, g ? HIGH : LOW);
  digitalWrite(LED_BLUE, b ? HIGH : LOW);
}