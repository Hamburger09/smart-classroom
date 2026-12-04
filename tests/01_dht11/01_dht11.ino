// Test 1: DHT11 temperature & humidity sensor
// Wiring: DHT11 S (data) -> UNO D2, + -> 5V, - -> GND
// Based on the "DHTtester" example from the Adafruit DHT sensor library
// https://github.com/adafruit/DHT-sensor-library

#include <DHT.h>

#define DHTPIN 2       // data pin of the sensor
#define DHTTYPE DHT11  // sensor model

DHT dht(DHTPIN, DHTTYPE);

void setup() {
  Serial.begin(9600);
  Serial.println("DHT11 test started");
  dht.begin();
}

void loop() {
  delay(2000);  // DHT11 can only be read about once every 2 seconds

  float humidity = dht.readHumidity();
  float temperature = dht.readTemperature();  // Celsius

  if (isnan(humidity) || isnan(temperature)) {
    Serial.println("Failed to read from DHT11 - check wiring");
    return;
  }

  Serial.print("Temperature: ");
  Serial.print(temperature);
  Serial.print(" C   Humidity: ");
  Serial.print(humidity);
  Serial.println(" %");
}
