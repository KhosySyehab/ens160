void setup() {
  // 1. Mulai Serial (Kecepatan standar)
  Serial.begin(115200);
  
  // Beri jeda 2 detik agar kamu sempat buka Serial Monitor
  delay(2000); 

  Serial.println("\n\n=== CEK DENYUT NADI ===");
  Serial.println("1. Serial Monitor: OK");

  // 2. Cek LED
  pinMode(15, OUTPUT); // Merah
  pinMode(2, OUTPUT);  // Hijau
  pinMode(4, OUTPUT);  // Biru
  
  Serial.println("2. Mulai Tes LED...");
}

void loop() {
  Serial.println("Detak Jantung... (LED Merah)");
  digitalWrite(15, HIGH); delay(500); digitalWrite(15, LOW);
  
  Serial.println("Detak Jantung... (LED Hijau)");
  digitalWrite(2, HIGH); delay(500); digitalWrite(2, LOW);
  
  Serial.println("Detak Jantung... (LED Biru)");
  digitalWrite(4, HIGH); delay(500); digitalWrite(4, LOW);
  
  delay(1000);
}