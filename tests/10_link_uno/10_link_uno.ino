// Test 10 (UNO side): serial link between UNO and NodeMCU
// Wiring:
//   UNO D11 (TX) -> 1k resistor -> NodeMCU D5, and that same point -> 2k resistor -> GND
//                   (voltage divider: 5 V becomes ~3.3 V, safe for the NodeMCU)
//   NodeMCU D6 (TX) -> UNO D10 (RX)
//   NodeMCU GND -> UNO GND
// Upload 10_link_nodemcu to the NodeMCU at the same time.
// UNO sends a message every 2 s; "LIGHT:1" / "LIGHT:0" from the NodeMCU switch the LEDs on D13.

#include <SoftwareSerial.h>

SoftwareSerial nodeSerial(10, 11);  // RX, TX

#define LIGHT_PIN 13

char buffer[24];
byte length = 0;
int counter = 0;
unsigned long lastSend = 0;

void setup() {
  Serial.begin(9600);
  nodeSerial.begin(9600);
  pinMode(LIGHT_PIN, OUTPUT);
  Serial.println("UNO link test started");
}

void loop() {
  if (millis() - lastSend >= 2000) {
    lastSend = millis();
    counter++;
    nodeSerial.print("Hello from UNO #");
    nodeSerial.println(counter);
    Serial.print("Sent message #");
    Serial.println(counter);
  }

  // read a full line from the NodeMCU
  while (nodeSerial.available() > 0) {
    char c = nodeSerial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      buffer[length] = '\0';
      Serial.print("Received from NodeMCU: ");
      Serial.println(buffer);

      if (strcmp(buffer, "LIGHT:1") == 0) digitalWrite(LIGHT_PIN, HIGH);
      if (strcmp(buffer, "LIGHT:0") == 0) digitalWrite(LIGHT_PIN, LOW);
      length = 0;
    } else if (length < 23) {
      buffer[length++] = c;
    }
  }
}
