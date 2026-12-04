// Test 9: NodeMCU (ESP8266) Wi-Fi connection
// Board: Tools -> Board -> ESP8266 Boards -> NodeMCU 1.0 (ESP-12E Module)
// Serial Monitor: 115200 baud
// The phone hotspot must be 2.4 GHz - the ESP8266 cannot see 5 GHz networks

#include <ESP8266WiFi.h>

const char* WIFI_SSID = "YOUR_HOTSPOT_NAME";
const char* WIFI_PASSWORD = "YOUR_HOTSPOT_PASSWORD";

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println();
  Serial.print("Connecting to ");
  Serial.println(WIFI_SSID);

  WiFi.mode(WIFI_STA);  // act as a normal Wi-Fi client
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
    if (millis() - start > 30000) {
      Serial.println();
      Serial.println("Could not connect - check name/password and that the hotspot is 2.4 GHz");
      start = millis();
    }
  }

  Serial.println();
  Serial.println("Wi-Fi connected!");
  Serial.print("IP address: ");
  Serial.println(WiFi.localIP());
}

void loop() {
  Serial.print("Still connected, signal strength: ");
  Serial.print(WiFi.RSSI());  // closer to 0 = stronger, e.g. -50 is good, -85 is weak
  Serial.println(" dBm");
  delay(5000);
}
