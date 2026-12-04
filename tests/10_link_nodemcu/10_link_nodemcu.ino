// Test 10 (NodeMCU side): serial link between UNO and NodeMCU
// Works as a bridge:
//   everything the UNO sends     -> shown in this Serial Monitor
//   everything you type here     -> sent to the UNO (try LIGHT:1 and LIGHT:0)
// Wiring: see 10_link_uno.ino
// Board: NodeMCU 1.0 (ESP-12E Module), Serial Monitor 115200 baud, line ending "New Line"

#include <SoftwareSerial.h>

SoftwareSerial unoSerial(D5, D6);  // RX = D5, TX = D6

void setup() {
  Serial.begin(115200);
  unoSerial.begin(9600);  // must match the UNO side
  delay(500);
  Serial.println();
  Serial.println("NodeMCU link test started - type LIGHT:1 or LIGHT:0");
}

void loop() {
  // UNO -> PC
  while (unoSerial.available() > 0) {
    Serial.write(unoSerial.read());
  }

  // PC -> UNO
  while (Serial.available() > 0) {
    unoSerial.write(Serial.read());
  }
}
