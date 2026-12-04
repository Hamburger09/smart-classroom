// Test 2: HC-SR501 PIR motion sensor
// Wiring: PIR OUT -> UNO D3, VCC -> 5V, GND -> GND
// The UNO's built-in LED (pin 13) lights up while motion is detected

#define PIR_PIN 3
#define LED_PIN 13

int lastState = LOW;

void setup() {
  Serial.begin(9600);
  pinMode(PIR_PIN, INPUT);
  pinMode(LED_PIN, OUTPUT);
  Serial.println("PIR test started - wait ~60 s for the sensor to warm up");
}

void loop() {
  int motion = digitalRead(PIR_PIN);  // HIGH = motion, LOW = no motion
  digitalWrite(LED_PIN, motion);

  // only print when the state changes, so the monitor is not flooded
  if (motion != lastState) {
    if (motion == HIGH) {
      Serial.println("Motion detected!");
    } else {
      Serial.println("No motion");
    }
    lastState = motion;
  }

  delay(100);
}
