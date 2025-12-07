#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <ScioSense_ENS160.h>
#include <Adafruit_AHTX0.h>

// --- KONFIGURASI HARDWARE ---
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
// Reset pin -1 karena dibagi dengan reset ESP
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

ScioSense_ENS160 ens160(0x53);
Adafruit_AHTX0 aht;

// Flag Status (Untuk menandai mana yang hidup/mati)
bool statusOLED = false;
bool statusAHT  = false;
bool statusENS  = false;

// Pin LED
#define LED_RED   15
#define LED_GREEN 2
#define LED_BLUE  4

void setup() {
  // 1. SERIAL START (Paling Pertama)
  Serial.begin(115200);
  while (!Serial) delay(10);
  
  // JEDA KRUSIAL: Tunggu 3 detik agar sensor bangun tidur sepenuhnya
  // Ini obat untuk masalah "Hang" saat boot
  delay(3000); 

  Serial.println("\n\n=== SYSTEM BOOT ===");
  Serial.println("Status: Power Stabilized.");

  // 2. INIT I2C
  Serial.print("Step 1: Init I2C (21, 22)... ");
  Wire.begin(21, 22);
  delay(500);
  Serial.println("OK");

  // 3. INIT OLED
  Serial.print("Step 2: Init OLED (0x3C)... ");
  if(display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("OK");
    statusOLED = true;
    display.clearDisplay();
    display.setTextColor(WHITE);
    display.setTextSize(1);
    display.setCursor(0,0);
    display.println("BOOTING SYSTEM...");
    display.display();
  } else {
    Serial.println("FAILED (Lanjut tanpa Layar)");
    statusOLED = false;
  }

  // 4. INIT AHT21 (Suhu)
  Serial.print("Step 3: Init AHT21 (0x38)... ");
  if (aht.begin()) {
    Serial.println("OK");
    statusAHT = true;
  } else {
    Serial.println("FAILED (Sensor Suhu Skip)");
    statusAHT = false;
  }

  // 5. INIT ENS160 (Gas)
  Serial.print("Step 4: Init ENS160 (0x53)... ");
  if (ens160.begin()) {
    Serial.println("OK");
    statusENS = true;
    ens160.setMode(ENS160_OPMODE_STD);
  } else {
    Serial.println("FAILED (Sensor Gas Skip)");
    statusENS = false;
  }

  // 6. INIT LED
  Serial.print("Step 5: Init LED... ");
  pinMode(LED_RED, OUTPUT);
  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_BLUE, OUTPUT);
  Serial.println("OK");
  
  // Selesai Setup
  Serial.println("=== SETUP COMPLETE ===\n");
  if(statusOLED) {
    display.setCursor(0, 10);
    display.println("Setup Done.");
    display.display();
    delay(1000);
  }
}

void loop() {
  // Variabel Default (Jika sensor mati, pakai angka ini)
  float t = 25.0; 
  float h = 50.0;
  uint8_t aqi = 0;
  uint16_t tvoc = 0;
  uint16_t eco2 = 400;

  // --- 1. BACA SUHU (AHT) ---
  if (statusAHT) {
    sensors_event_t humidity, temp;
    aht.getEvent(&humidity, &temp);
    t = temp.temperature;
    h = humidity.relative_humidity;
  }

  // --- 2. BACA GAS (ENS) ---
  if (statusENS) {
    // Kirim data suhu ke ENS agar akurat
    if (statusAHT) {
      ens160.set_envdata(t, h);
    }
    
    if (ens160.available()) {
      ens160.measure(true);
      ens160.measureRaw(true);
      aqi  = ens160.getAQI();
      tvoc = ens160.getTVOC();
      eco2 = ens160.geteCO2();
    }
  }

  // --- 3. LOG KE SERIAL ---
  Serial.print("[Sensor] AQI: "); Serial.print(aqi);
  Serial.print(" | TVOC: "); Serial.print(tvoc);
  Serial.print(" | Temp: "); Serial.print(t, 1);
  Serial.print(" | Hum: "); Serial.println(h, 0);

  // --- 4. UPDATE OLED ---
  if (statusOLED) {
    updateDisplay(aqi, tvoc, eco2, t, h);
  }

  // --- 5. UPDATE LED ---
  updateLED(aqi);

  // Kedipkan LED built-in (jika ada) atau delay
  delay(2000); 
}

// --- FUNGSI TAMPILAN ---
void updateDisplay(uint8_t aqi, uint16_t tvoc, uint16_t eco2, float t, float h) {
  display.clearDisplay();
  
  // Baris Atas: Info Hardware
  display.setTextSize(1);
  display.setCursor(0,0);
  if(!statusAHT) display.print("!AHT "); 
  if(!statusENS) display.print("!ENS ");
  
  // Tampilkan Suhu/Lembap
  display.setCursor(40, 0);
  display.print("T:"); display.print(t,0); 
  display.print(" H:"); display.print(h,0);
  
  display.drawLine(0, 9, 128, 9, WHITE);

  // Baris Utama: AQI
  display.setCursor(0, 15);
  display.setTextSize(2);
  display.print("AQI: "); display.println(aqi);

  // Baris Detail
  display.setTextSize(1);
  display.setCursor(0, 35);
  display.print("TVOC: "); display.print(tvoc); display.println(" ppb");
  display.setCursor(0, 45);
  display.print("eCO2: "); display.print(eco2); display.println(" ppm");
  
  // Status Bar Bawah
  display.fillRect(0, 56, 128, 8, WHITE);
  display.setTextColor(BLACK, WHITE);
  display.setCursor(2, 56);
  
  if (aqi == 0) display.print("WARMING UP..."); // AQI 0 biasanya pemanasan
  else if (aqi <= 2) display.print("AMAN");
  else if (aqi == 3) display.print("WASPADA");
  else display.print("BAHAYA!");
  
  display.setTextColor(WHITE); // Kembalikan warna
  display.display();
}

void updateLED(uint8_t aqi) {
  // Matikan semua dulu
  setRGB(0,0,0);
  
  if (aqi == 0) {
    // Mode Warming Up: Kedip Biru Singkat
    setRGB(0, 0, 1); delay(100); setRGB(0, 0, 0);
  } 
  else if (aqi <= 2) {
    setRGB(0, 1, 0); // Hijau
  } else if (aqi == 3) {
    setRGB(1, 1, 0); // Kuning
  } else {
    setRGB(1, 0, 0); // Merah
  }
}

void setRGB(bool r, bool g, bool b) {
  digitalWrite(LED_RED, r ? HIGH : LOW);
  digitalWrite(LED_GREEN, g ? HIGH : LOW);
  digitalWrite(LED_BLUE, b ? HIGH : LOW);
}