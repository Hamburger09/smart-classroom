// Test 7: DC fan motor through the ULN2003 driver board
// The UNO pin can't power a motor directly, so D6 only switches the
// ULN2003 channel 1, and the motor current comes from the power module.
// Wiring:
//   UNO D6           -> ULN2003 IN1
//   ULN2003 +  / -   -> power module 5V / GND
//   Motor wire 1     -> power module 5V
//   Motor wire 2     -> ULN2003 connector pin 1 (the end opposite the red wire)
// In the Serial Monitor type: 1 = full speed, 2 = half speed, 0 = off

#define FAN_PIN 6  // PWM pin, so we can control speed

void setup() {
  Serial.begin(9600);
  pinMode(FAN_PIN, OUTPUT);
  analogWrite(FAN_PIN, 0);
  Serial.println("Fan test started - type 1 (full), 2 (half) or 0 (off)");
}

void loop() {
  if (Serial.available() > 0) {
    char command = Serial.read();

    if (command == '1') {
      analogWrite(FAN_PIN, 255);
      Serial.println("Fan FULL speed");
    } else if (command == '2') {
      analogWrite(FAN_PIN, 150);  // a very low value may not be enough to start the motor
      Serial.println("Fan HALF speed");
    } else if (command == '0') {
      analogWrite(FAN_PIN, 0);
      Serial.println("Fan OFF");
    }
  }
}
