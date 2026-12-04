// Test 8: LCD 1602 with I2C backpack
// Wiring: GND -> GND, VCC -> 5V, SDA -> A4, SCL -> A5
// Library: "LiquidCrystal I2C" by Frank de Brabander (Library Manager)
// The sketch first scans the I2C bus to find the LCD's address (usually 0x27 or 0x3F)

#include <Wire.h>
#include <LiquidCrystal_I2C.h>

LiquidCrystal_I2C* lcd;

// returns the first I2C address that answers, or 0 if nothing is found
byte findI2CAddress() {
  for (byte address = 1; address < 127; address++) {
    Wire.beginTransmission(address);
    if (Wire.endTransmission() == 0) {
      return address;
    }
  }
  return 0;
}

void setup() {
  Serial.begin(9600);
  Wire.begin();

  byte address = findI2CAddress();
  if (address == 0) {
    Serial.println("No I2C device found - check SDA/SCL wiring");
    while (true) {}  // stop here
  }

  Serial.print("LCD found at address 0x");
  Serial.println(address, HEX);

  lcd = new LiquidCrystal_I2C(address, 16, 2);  // 16 columns, 2 rows
  lcd->init();
  lcd->backlight();
  lcd->setCursor(0, 0);
  lcd->print("Smart Classroom");
}

void loop() {
  // second row: seconds since start, to show the display is updating
  lcd->setCursor(0, 1);
  lcd->print("Uptime: ");
  lcd->print(millis() / 1000);
  lcd->print(" s   ");
  delay(1000);
}
