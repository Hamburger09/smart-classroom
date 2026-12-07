# Smart Classroom Energy Saver

IoT prototype for 6COSC014C Internet of Things. Sensors in a classroom detect whether the room
is occupied, dark, hot or noisy, and the system switches the lights, fan, window and alarm
automatically. A web dashboard shows live data, charts and an energy analysis, and lets
authorised users control the classroom remotely, by button or by voice. A webcam counts
people using computer vision.

- **Live dashboard:** https://smart-classroom-dilshod.netlify.app/ *(login required)*
- **Circuit diagram:** https://app.cirkitdesigner.com/project/2810f512-73c1-4ad9-8cc6-6fb92ced98ab
- **Network diagram:** Cisco Packet Tracer file (`.pkt`), submitted alongside the code

## Architecture

```
EDGE                         FOG                              CLOUD
Arduino UNO  --serial-->  NodeMCU ESP8266  --Wi-Fi/HTTPS-->  Firebase (Realtime DB,
sensors + actuators       gateway                            Authentication, Hosting)
                          Laptop: dashboard + camera AI  <-->       ^
                                                                    |
                                                      Web dashboard (any phone/laptop)
```

## Project structure

| Folder / file | Contents |
|---|---|
| `firmware/uno_classroom/` | Arduino UNO sketch: reads sensors, runs the automatic rules, drives actuators, sends a JSON status line every 2 s |
| `firmware/nodemcu_gateway/` | NodeMCU sketch: Wi-Fi gateway between the UNO and Firebase |
| `firmware/nodemcu_gateway/secrets.example.h` | Template for Wi-Fi and Firebase credentials |
| `web/public/` | Web dashboard (HTML, CSS, JavaScript) |
| `web/database.rules.json` | Firebase database security rules |
| `web/firebase.json`, `web/.firebaserc` | Firebase Hosting configuration |
| `tests/` | Small sketches used to test each component on its own |

## Hardware and pins (Arduino UNO)

| Pin | Component |
|---|---|
| D2 | DHT11 temperature and humidity |
| D3 | HC-SR501 PIR motion sensor |
| D4, D5, D7, D8 | ULN2003 IN1–IN4 → 28BYJ-48 stepper (fan) |
| D9 | SG90 servo (window) |
| D10 | ← NodeMCU D6 (serial RX) |
| D11 | → 1 kΩ / 2 kΩ voltage divider → NodeMCU D5 (serial TX) |
| D12 | Buzzer module |
| D13 | 2 white LEDs (classroom lights), each with a 220 Ω resistor |
| A0 | Photoresistor with a 10 kΩ resistor |
| A1 | Sound sensor (AO) |
| A4 / A5 | LCD 1602 I2C (SDA / SCL) |

The servo and stepper are powered from an MB102 breadboard power module (5 V), with its ground
joined to the UNO's ground.

## How to run

### 1. Arduino UNO
1. Arduino IDE → install the libraries **DHT sensor library** (Adafruit) and **LiquidCrystal I2C**.
2. Open `firmware/uno_classroom/uno_classroom.ino`, select **Arduino Uno** and upload.

### 2. NodeMCU
1. Add the ESP8266 boards (Boards Manager URL
   `http://arduino.esp8266.com/stable/package_esp8266com_index.json`) and install the
   **Firebase Arduino Client Library for ESP8266 and ESP32** (Mobizt).
2. Copy `secrets.example.h` to `secrets.h` and fill in the Wi-Fi (2.4 GHz) and Firebase values.
3. Open `firmware/nodemcu_gateway/nodemcu_gateway.ino`, select **NodeMCU 1.0 (ESP-12E Module)** and upload.

### 3. Web dashboard
- Local test: `npx http-server web/public -p 5500 -c-1`, then open http://localhost:5500
- Publish: in the `web` folder run `npx firebase-tools deploy --only hosting`

## Commands (UNO serial protocol)

`LIGHT:1/0`, `FAN:1/0`, `WINDOW:1/0`, `BUZZER:1/0`, `AUTO:1/0`, `PEOPLE:n` (camera count).
The same commands can be typed into the Serial Monitor for testing.

## Libraries and references

- Adafruit DHT sensor library — https://github.com/adafruit/DHT-sensor-library
- LiquidCrystal I2C library (Arduino Library Manager)
- Firebase Arduino Client Library (Mobizt) — https://github.com/mobizt/Firebase-ESP-Client
- ESP8266 Arduino core — https://github.com/esp8266/Arduino
- Firebase Web SDK — https://firebase.google.com/docs
- Chart.js — https://www.chartjs.org
- TensorFlow.js COCO-SSD — https://github.com/tensorflow/tfjs-models/tree/master/coco-ssd
- Web Speech API — https://developer.mozilla.org/en-US/docs/Web/API/Web_Speech_API
- Random Nerd Tutorials (serial link and ESP8266 + Firebase guides) — https://randomnerdtutorials.com
