// Test 6: SG90 servo - classroom window
// Wiring: orange (signal) -> D9, red -> 5V (power module), brown -> GND
// In the Serial Monitor type:
//   o        -> open window
//   c        -> close window
//   a number -> move to that angle (e.g. 45), to find the servo's safe range

#include <Servo.h>

#define SERVO_PIN 9
// 0 and 180 can push cheap SG90s into their end stops (buzzing, not moving),
// so stay a bit inside the range
#define WINDOW_CLOSED 20   // angle in degrees
#define WINDOW_OPEN 110

Servo windowServo;

void setup() {
  Serial.begin(9600);
  windowServo.attach(SERVO_PIN);
  windowServo.write(WINDOW_CLOSED);
  Serial.println("Servo test started - type o, c or an angle (10-170)");
}

void loop() {
  if (Serial.available() > 0) {
    char command = Serial.peek();

    if (command == 'o') {
      Serial.read();
      windowServo.write(WINDOW_OPEN);
      Serial.println("Window OPEN");
    } else if (command == 'c') {
      Serial.read();
      windowServo.write(WINDOW_CLOSED);
      Serial.println("Window CLOSED");
    } else if (isDigit(command)) {
      int angle = Serial.parseInt();
      angle = constrain(angle, 10, 170);
      windowServo.write(angle);
      Serial.print("Moved to ");
      Serial.print(angle);
      Serial.println(" degrees");
    } else {
      Serial.read();  // ignore newline and other characters
    }
  }
}
