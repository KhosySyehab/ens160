#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h> // Balik ke library SSD1306
#include <ScioSense_ENS160.h>
#include <Adafruit_AHTX0.h>

// KONFIGURASI LAYAR
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

// SENSOR
ScioSense_ENS160 ens160(0x53);
Adafruit_AHTX0 aht;

// PIN LED
#define LED_RED   15
#define LED_GREEN 2
#define LED_BLUE  4

// Status Global
bool ahtConnected = false;
bool ensConnected = false;

void setup() {
  Serial.begin(115200);
  while (!Serial) delay(10);

  // 1. SETTING I2C & PIN
  Wire.begin(21, 22);
  pinMode(LED_RED, OUTPUT);
  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_BLUE, OUTPUT);

  // 2. INIT OLED (Coba paksa alamat 0x3C)
  if(!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println(F("OLED GAGAL! Cek Kabel."));
    // Lanjut aja biar serial monitor jalan
  }
  display.clearDisplay();
  display.setTextColor(WHITE);
  display.setTextSize(1);
  display.setCursor(0,0);
  display.println("BOOTING SYSTEM...");
  display.display();
  delay(1000);

  // 3. COBA INIT SENSOR PERTAMA KALI
  connectSensors();
}

void connectSensors() {
  Serial.println("--- MENCOBA KONEKSI SENSOR ---");
  
  // AHT21
  if (!ahtConnected) {
    if (aht.begin()) {
      Serial.println("AHT21: BERHASIL CONNECT!");
      ahtConnected = true;
    } else {
      Serial.println("AHT21: GAGAL (Retrying later...)");
    }
  }

  // ENS160
  if (!ensConnected) {
    if (ens160.begin()) {
      Serial.println("ENS160: BERHASIL CONNECT!");
      ensConnected = true;
      ens160.setMode(ENS160_OPMODE_STD);
    } else {
      Serial.println("ENS160: GAGAL (Retrying later...)");
    }
  }
}

void loop() {
  // JIKA SENSOR MATI, COBA HIDUPKAN LAGI (AUTO-RECOVERY)
  if (!ahtConnected || !ensConnected) {
    connectSensors();
    delay(1000); // Beri waktu nafas
  }

  // DATA DEFAULT (Tanda Sensor Mati)
  float t = 0.0;
  float h = 0.0;
  uint8_t aqi = 0;
  uint16_t tvoc = 0;
  uint16_t eco2 = 0;

  // BACA DATA (Hanya jika connect)
  if (ahtConnected) {
    sensors_event_t humidity, temp;
    aht.getEvent(&humidity, &temp);
    t = temp.temperature;
    h = humidity.relative_humidity;
  }

  if (ensConnected) {
    if (ahtConnected) ens160.set_envdata(t, h);
    
    if (ens160.available()) {
      ens160.measure(true);
      ens160.measureRaw(true);
      aqi = ens160.getAQI();
      tvoc = ens160.getTVOC();
      eco2 = ens160.geteCO2();
    }
  }

  // SERIAL MONITOR (Untuk Debug)
  Serial.print("Status AHT: "); Serial.print(ahtConnected ? "OK" : "MATI");
  Serial.print(" | Status ENS: "); Serial.print(ensConnected ? "OK" : "MATI");
  Serial.print(" || Temp: "); Serial.print(t);
  Serial.print(" | AQI: "); Serial.println(aqi);

  // TAMPILAN OLED
  updateScreen(t, h, aqi, tvoc, eco2);
  
  // LED
  updateLED(aqi);

  delay(2000);
}

void updateScreen(float t, float h, uint8_t aqi, uint16_t tvoc, uint16_t eco2) {
  display.clearDisplay();
  
  // BARIS 1: STATUS KONEKSI
  display.setCursor(0, 0);
  if (!ahtConnected || !ensConnected) {
    display.print("SENSOR ERROR! (Cek CS)");
  } else {
    display.print("T:"); display.print(t, 1); 
    display.print(" H:"); display.print(h, 0); display.print("%");
  }
  display.drawLine(0, 10, 128, 10, WHITE);

  // BARIS 2: AQI
  display.setCursor(0, 15);
  display.setTextSize(2);
  display.print("AQI: "); display.println(aqi);

  // BARIS 3: DETAIL
  display.setTextSize(1);
  display.setCursor(0, 35);
  display.print("TVOC: "); display.print(tvoc);
  display.setCursor(0, 45);
  display.print("eCO2: "); display.print(eco2);

  // BARIS 4: STATUS AMAN/BAHAYA
  display.fillRect(0, 56, 128, 8, WHITE);
  display.setTextColor(BLACK, WHITE);
  display.setCursor(2, 56);
  
  if (!ensConnected) display.print("CONNECTING...");
  else if (aqi <= 2) display.print("AMAN");
  else if (aqi == 3) display.print("WASPADA");
  else display.print("BAHAYA!");

  display.setTextColor(WHITE);
  display.display();
}

void updateLED(uint8_t aqi) {
  // Matikan dulu
  digitalWrite(LED_RED, LOW);
  digitalWrite(LED_GREEN, LOW);
  digitalWrite(LED_BLUE, LOW);

  if (!ensConnected || aqi == 0) {
    // KEDIP BIRU (Tanda Error / Warming Up)
    digitalWrite(LED_BLUE, HIGH); delay(100); digitalWrite(LED_BLUE, LOW);
  } else if (aqi <= 2) {
    digitalWrite(LED_GREEN, HIGH);
  } else if (aqi == 3) {
    digitalWrite(LED_RED, HIGH); digitalWrite(LED_GREEN, HIGH); // Kuning
  } else {
    digitalWrite(LED_RED, HIGH);
  }
}