/*
 * MONITOR UDARA - VERSI ANTI-MACET (ROBUST)
 * Fix: Menangani AHT21 yang susah connect
 */

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <ScioSense_ENS160.h>
#include <Adafruit_AHTX0.h>

// --- KONFIGURASI ---
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

ScioSense_ENS160 ens160(0x53);
Adafruit_AHTX0 aht;

// Variabel Status Sensor
bool aht_status = false; 
bool ens_status = false;

// Pin LED
#define LED_RED   15
#define LED_GREEN 2
#define LED_BLUE  4

void setup() {
  Serial.begin(115200);
  while (!Serial) delay(10);
  
  // Paksa Inisialisasi Wire di Pin yang benar
  Wire.begin(21, 22); 
  delay(500); // Beri waktu sensor bangun tidur

  // 1. Init LED
  pinMode(LED_RED, OUTPUT);
  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_BLUE, OUTPUT);
  
  // Tes LED Singkat
  setRGB(1, 0, 0); delay(100);
  setRGB(0, 1, 0); delay(100);
  setRGB(0, 0, 1); delay(100);
  setRGB(0, 0, 0);

  // 2. Init OLED
  if(!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("OLED ERROR");
    for(;;);
  }
  display.clearDisplay();
  display.setTextColor(WHITE);
  display.setTextSize(1);
  display.setCursor(0,0);
  display.println("System Booting...");
  display.display();
  delay(1000);

  // 3. Init AHT21 (DENGAN PERCOBAAN BERULANG)
  display.setCursor(0, 15);
  display.print("AHT21: ");
  display.display();
  
  int retry = 0;
  while (retry < 5) { // Coba 5 kali
    if (aht.begin()) {
      aht_status = true;
      break;
    }
    Serial.println("AHT21 Gagal, mencoba lagi...");
    delay(500); // Tunggu setengah detik sebelum coba lagi
    retry++;
  }

  if (aht_status) {
    Serial.println("AHT21 OK");
    display.println("OK");
  } else {
    Serial.println("AHT21 MENYERAH (BYPASS)");
    display.println("SKIP (Error)");
  }
  display.display();

  // 4. Init ENS160
  display.setCursor(0, 25);
  display.print("ENS160: ");
  display.display();

  if (ens160.begin()) {
    Serial.println("ENS160 OK");
    display.println("OK");
    ens_status = true;
    ens160.setMode(ENS160_OPMODE_STD);
  } else {
    Serial.println("ENS160 GAGAL");
    display.println("ERROR");
    ens_status = false;
  }
  display.display();
  
  delay(2000);
}

void loop() {
  float t = 25.0; // Nilai default jika AHT rusak
  float h = 50.0;

  // A. Baca AHT21 (Hanya jika status OK)
  if (aht_status) {
    sensors_event_t humidity, temp;
    aht.getEvent(&humidity, &temp);
    t = temp.temperature;
    h = humidity.relative_humidity;
  }

  // B. Baca ENS160 (Hanya jika status OK)
  if (ens_status && ens160.available()) {
    // Kirim data kompensasi (pakai nilai asli atau default)
    ens160.set_envdata(t, h);
    
    ens160.measure(true);
    ens160.measureRaw(true);

    uint8_t AQI = ens160.getAQI();
    uint16_t TVOC = ens160.getTVOC();
    uint16_t eCO2 = ens160.geteCO2();

    // Serial Monitor
    Serial.print("AQI: "); Serial.print(AQI);
    Serial.print(" | T: "); Serial.print(t, 1);
    Serial.print(" | H: "); Serial.println(h, 0);

    updateDisplay(AQI, TVOC, eCO2, t, h);
    updateLED(AQI);
  } 
  else if (!ens_status) {
    // Jika Sensor Gas Mati Total
    display.clearDisplay();
    display.setCursor(0,0);
    display.println("SENSOR GAS RUSAK!");
    display.println("Cek Kabel / Modul");
    display.display();
    setRGB(1, 0, 0); // Merah Terus
    delay(1000);
    setRGB(0, 0, 0);
  }
  
  delay(2000); 
}

// --- FUNGSI TAMPILAN ---
void updateDisplay(uint8_t aqi, uint16_t tvoc, uint16_t eco2, float t, float h) {
  display.clearDisplay();
  
  // Header
  display.setTextSize(1);
  display.setCursor(0, 0);
  if (aht_status) {
    display.print("T:"); display.print(t, 1); display.print("C ");
    display.print("H:"); display.print(h, 0); display.println("%");
  } else {
    display.println("T: --  H: -- (Err)");
  }
  display.drawLine(0, 9, 128, 9, WHITE);

  // AQI
  display.setCursor(0, 14);
  display.setTextSize(2);
  display.print("AQI: "); display.println(aqi);
  
  // Detail
  display.setTextSize(1);
  display.setCursor(0, 34);
  display.print("TVOC: "); display.print(tvoc); display.println(" ppb");
  display.setCursor(0, 44);
  display.print("eCO2: "); display.print(eco2); display.println(" ppm");

  // Status
  display.fillRect(0, 55, 128, 9, WHITE);
  display.setTextColor(BLACK, WHITE);
  display.setCursor(2, 56);
  if(aqi <= 2) display.print("AMAN");
  else if(aqi == 3) display.print("WASPADA");
  else display.print("BAHAYA!");
  
  display.setTextColor(WHITE);
  display.display();
}

void updateLED(uint8_t aqi) {
  if (aqi <= 2) setRGB(0, 1, 0);
  else if (aqi == 3) setRGB(1, 1, 0);
  else setRGB(1, 0, 0);
}

void setRGB(bool r, bool g, bool b) {
  digitalWrite(LED_RED, r ? HIGH : LOW);
  digitalWrite(LED_GREEN, g ? HIGH : LOW);
  digitalWrite(LED_BLUE, b ? HIGH : LOW);
}