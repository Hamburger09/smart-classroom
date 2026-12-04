// Test 5: Classroom lights (2 white LEDs) + buzzer
// Wiring:
//   D13 -> 220 ohm -> LED long leg, LED short leg -> GND   (x2, each LED with its own resistor)
//   Buzzer module: S -> D12, + -> 5V, - -> GND
//   (bare buzzer: longer leg / "+" side -> D12, other leg -> GND)
// tone() is used so it works with both active and passive buzzers

#define LIGHT_PIN 13
#define BUZZER_PIN 12

void setup() {
  Serial.begin(9600);
  pinMode(LIGHT_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  Serial.println("LED + buzzer test started");
}

void loop() {
  Serial.println("Lights ON");
  digitalWrite(LIGHT_PIN, HIGH);
  delay(2000);

  Serial.println("Lights OFF");
  digitalWrite(LIGHT_PIN, LOW);
  delay(1000);

  Serial.println("Buzzer: 3 beeps");
  for (int i = 0; i < 3; i++) {
    tone(BUZZER_PIN, 1000);  // 1000 Hz
    delay(200);
    noTone(BUZZER_PIN);
    delay(200);
  }
  delay(2000);
}
