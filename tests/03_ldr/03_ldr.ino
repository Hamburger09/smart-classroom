// Test 3: Photoresistor (LDR) - daylight level
// Wiring (voltage divider): 5V -> LDR -> A0 -> 10k resistor -> GND
// More light = lower LDR resistance = higher reading (0..1023)

#define LDR_PIN A0

void setup() {
  Serial.begin(9600);
  Serial.println("LDR test started");
}

void loop() {
  int light = analogRead(LDR_PIN);

  Serial.print("Light level: ");
  Serial.print(light);

  // threshold is a first guess - adjust after looking at real readings
  if (light < 400) {
    Serial.println("  -> DARK");
  } else {
    Serial.println("  -> BRIGHT");
  }

  delay(500);
}
