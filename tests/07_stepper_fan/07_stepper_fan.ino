// Test 7: 28BYJ-48 stepper motor + ULN2003 board - ventilation fan / blinds
// Wiring:
//   ULN2003 IN1 -> D4, IN2 -> D5, IN3 -> D7, IN4 -> D8
//   ULN2003 + / - -> power module 5V / GND (columns X / Y)
// In the Serial Monitor type: 1 = run, 0 = stop, r = reverse direction
// Uses the built-in Arduino Stepper library

#include <Stepper.h>

#define IN1 4
#define IN2 5
#define IN3 7
#define IN4 8

const int STEPS_PER_REV = 2048;  // 28BYJ-48 in full-step mode

// the library needs the pins in the order IN1, IN3, IN2, IN4 for this motor
Stepper fanMotor(STEPS_PER_REV, IN1, IN3, IN2, IN4);

bool running = false;
int direction = 1;  // 1 = forward, -1 = backward

void setup() {
  Serial.begin(9600);
  fanMotor.setSpeed(12);  // rpm - about 15 is the maximum for this motor
  Serial.println("Stepper test started - type 1 (run), 0 (stop), r (reverse)");
}

// switch all coils off so the motor does not heat up while stopped
void releaseMotor() {
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, LOW);
}

void loop() {
  if (Serial.available() > 0) {
    char command = Serial.read();

    if (command == '1') {
      running = true;
      Serial.println("Fan RUNNING");
    } else if (command == '0') {
      running = false;
      releaseMotor();
      Serial.println("Fan STOPPED");
    } else if (command == 'r') {
      direction = -direction;
      Serial.println("Direction reversed");
    }
  }

  // move in small chunks so new commands are still read quickly
  if (running) {
    fanMotor.step(32 * direction);
  }
}
