// Smart Classroom Energy Saver - Arduino UNO (edge device)
// Reads all sensors, controls all actuators, and talks to the NodeMCU
// (Wi-Fi gateway) over a serial link. The same commands can also be typed
// into the Serial Monitor for testing.
//
// Pin map:
//   D2  DHT11 data              A0  photoresistor (with 10k to GND)
//   D3  PIR OUT                 A1  sound sensor AO
//   D4  ULN2003 IN1 (stepper)   A4  LCD SDA
//   D5  ULN2003 IN2             A5  LCD SCL
//   D7  ULN2003 IN3
//   D8  ULN2003 IN4
//   D9  servo signal (window)
//   D10 RX  <- NodeMCU TX
//   D11 TX  -> voltage divider -> NodeMCU RX
//   D12 buzzer
//   D13 classroom lights (2 LEDs)
//
// Commands (one per line):  LIGHT:1  FAN:0  WINDOW:1  BUZZER:0  AUTO:1  PEOPLE:3
// Status sent every 2 s as one JSON line, e.g.
//   {"temp":25.1,"hum":40.0,"light":813,"noise":12,"motion":1,"occupied":1,...}
//
// Libraries: DHT sensor library (Adafruit), LiquidCrystal I2C (Frank de Brabander),
// Servo, Stepper, SoftwareSerial, Wire (built in)

#include <DHT.h>
#include <Servo.h>
#include <Stepper.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <SoftwareSerial.h>

// ---------- pins ----------
#define DHT_PIN 2
#define PIR_PIN 3
#define STEP_IN1 4
#define STEP_IN2 5
#define STEP_IN3 7
#define STEP_IN4 8
#define SERVO_PIN 9
#define NODE_RX 10
#define NODE_TX 11
#define BUZZER_PIN 12
#define LIGHT_PIN 13
#define LDR_PIN A0
#define SOUND_PIN A1

#define LCD_ADDRESS 0x27  // change to the address the LCD test printed (e.g. 0x3F)

// ---------- automation thresholds (tune these with your own readings) ----------
const int LIGHT_DARK = 400;           // below this the room is "dark"
const float TEMP_FAN = 27.0;          // fan on at/above this temperature (C)
const float TEMP_WINDOW = 28.0;       // window opens at/above this temperature
const float HUMIDITY_WINDOW = 60.0;   // ...or at/above this humidity (%)
const int NOISE_LOUD = 150;           // noise alert level
const unsigned long MOTION_HOLD = 30000;   // room counts as occupied 30 s after last motion
const unsigned long PEOPLE_VALID = 10000;  // camera count is trusted for 10 s
const unsigned long REPORT_INTERVAL = 2000;
const unsigned long NOISE_BEEP_GAP = 10000;

const int WINDOW_CLOSED = 20;  // servo angles that worked in the servo test
const int WINDOW_OPEN = 110;

// ---------- devices ----------
DHT dht(DHT_PIN, DHT11);
Servo windowServo;
Stepper fanMotor(2048, STEP_IN1, STEP_IN3, STEP_IN2, STEP_IN4);
LiquidCrystal_I2C lcd(LCD_ADDRESS, 16, 2);
SoftwareSerial nodeSerial(NODE_RX, NODE_TX);

// ---------- state ----------
float temperature = 0;
float humidity = 0;
int light = 0;
int noise = 0;
bool motion = false;
int peopleCount = -1;  // -1 = no camera data yet

bool autoMode = true;
bool lightsOn = false;
bool fanOn = false;
bool windowOpen = false;
bool buzzerOn = false;
bool buzzerWasOn = false;

unsigned long lastMotionTime = 0;
unsigned long lastPeopleUpdate = 0;
unsigned long lastReport = 0;
unsigned long lastNoiseBeep = 0;

// command buffers, one per input
char usbBuffer[24];
byte usbLength = 0;
char nodeBuffer[24];
byte nodeLength = 0;

void setup() {
  Serial.begin(9600);
  nodeSerial.begin(9600);

  pinMode(PIR_PIN, INPUT);
  pinMode(LIGHT_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  dht.begin();
  windowServo.attach(SERVO_PIN);
  fanMotor.setSpeed(12);

  lcd.init();
  lcd.backlight();
  lcd.print("Smart Classroom");
  lcd.setCursor(0, 1);
  lcd.print("Starting...");

  applyOutputs();
  Serial.println("Smart Classroom UNO ready");
}

void loop() {
  readCommands(Serial, usbBuffer, usbLength);
  readCommands(nodeSerial, nodeBuffer, nodeLength);

  // PIR is checked every loop so short movements are not missed
  motion = digitalRead(PIR_PIN) == HIGH;
  if (motion) {
    lastMotionTime = millis();
  }

  if (millis() - lastReport >= REPORT_INTERVAL) {
    lastReport = millis();
    readSensors();
    if (autoMode) {
      runAutomation();
    }
    applyOutputs();
    updateLcd();
    sendStatus(Serial);
    sendStatus(nodeSerial);
  }

  // the stepper only moves while it is being stepped, so step a little every loop
  if (fanOn) {
    fanMotor.step(32);
  }
}

// ---------- sensors ----------

void readSensors() {
  float h = dht.readHumidity();
  float t = dht.readTemperature();
  if (!isnan(h) && !isnan(t)) {  // keep the last good value if a read fails
    humidity = h;
    temperature = t;
  }

  light = analogRead(LDR_PIN);
  noise = readNoise();
}

// peak-to-peak microphone level over 50 ms (same method as the sound test)
int readNoise() {
  unsigned long start = millis();
  int minValue = 1023;
  int maxValue = 0;
  while (millis() - start < 50) {
    int sample = analogRead(SOUND_PIN);
    if (sample > maxValue) maxValue = sample;
    if (sample < minValue) minValue = sample;
  }
  return maxValue - minValue;
}

// occupied if the PIR saw motion recently OR the camera sees people.
// The camera covers the PIR's weakness: people sitting still.
bool isOccupied() {
  bool recentMotion = millis() - lastMotionTime < MOTION_HOLD;
  bool cameraSeesPeople = peopleCount > 0 && millis() - lastPeopleUpdate < PEOPLE_VALID;
  return recentMotion || cameraSeesPeople;
}

// ---------- automation ----------

void runAutomation() {
  bool occupied = isOccupied();

  lightsOn = occupied && light < LIGHT_DARK;
  fanOn = occupied && temperature >= TEMP_FAN;
  windowOpen = temperature >= TEMP_WINDOW || humidity >= HUMIDITY_WINDOW;

  // short warning beep when the class is too loud (not more than once per 10 s)
  if (occupied && noise > NOISE_LOUD && millis() - lastNoiseBeep > NOISE_BEEP_GAP) {
    tone(BUZZER_PIN, 1500, 300);
    lastNoiseBeep = millis();
  }
}

// ---------- actuators ----------

void applyOutputs() {
  digitalWrite(LIGHT_PIN, lightsOn ? HIGH : LOW);
  windowServo.write(windowOpen ? WINDOW_OPEN : WINDOW_CLOSED);

  if (!fanOn) {
    releaseFan();
  }

  // only touch the buzzer when its state changes, so short alert beeps are not cut off
  if (buzzerOn != buzzerWasOn) {
    if (buzzerOn) {
      tone(BUZZER_PIN, 1000);
    } else {
      noTone(BUZZER_PIN);
    }
    buzzerWasOn = buzzerOn;
  }
}

// switch the stepper coils off so it does not heat up while stopped
void releaseFan() {
  digitalWrite(STEP_IN1, LOW);
  digitalWrite(STEP_IN2, LOW);
  digitalWrite(STEP_IN3, LOW);
  digitalWrite(STEP_IN4, LOW);
}

// ---------- commands ----------

// collect characters until a newline, then handle the whole command
void readCommands(Stream &input, char *buffer, byte &length) {
  while (input.available() > 0) {
    char c = input.read();
    if (c == '\r') continue;
    if (c == '\n') {
      buffer[length] = '\0';
      if (length > 0) handleCommand(buffer);
      length = 0;
    } else if (length < 23) {
      buffer[length++] = c;
    }
  }
}

// command format NAME:VALUE, e.g. "FAN:1"
void handleCommand(char *command) {
  char *separator = strchr(command, ':');
  if (separator == NULL) return;
  *separator = '\0';
  char *name = command;
  int value = atoi(separator + 1);

  if (strcmp(name, "PEOPLE") == 0) {
    peopleCount = value;
    lastPeopleUpdate = millis();
    return;  // camera data is just an input, no need to answer
  }

  if (strcmp(name, "AUTO") == 0) {
    autoMode = value == 1;
  } else if (strcmp(name, "LIGHT") == 0) {
    lightsOn = value == 1;
    autoMode = false;  // manual control switches automation off
  } else if (strcmp(name, "FAN") == 0) {
    fanOn = value == 1;
    autoMode = false;
  } else if (strcmp(name, "WINDOW") == 0) {
    windowOpen = value == 1;
    autoMode = false;
  } else if (strcmp(name, "BUZZER") == 0) {
    buzzerOn = value == 1;
  } else {
    return;  // unknown command
  }

  // react immediately instead of waiting for the next 2 s report
  applyOutputs();
  updateLcd();
  sendStatus(Serial);
  sendStatus(nodeSerial);
}

// ---------- outputs to people and to the NodeMCU ----------

void updateLcd() {
  lcd.setCursor(0, 0);
  lcd.print("T:");
  lcd.print(temperature, 1);
  lcd.print("C H:");
  lcd.print((int)humidity);
  lcd.print("%   ");

  lcd.setCursor(0, 1);
  lcd.print(isOccupied() ? "Room:BUSY  " : "Room:EMPTY ");
  lcd.print(autoMode ? "AUTO " : "MAN  ");
}

// one JSON line with all readings and actuator states
void sendStatus(Stream &out) {
  out.print("{\"temp\":");     out.print(temperature, 1);
  out.print(",\"hum\":");      out.print(humidity, 1);
  out.print(",\"light\":");    out.print(light);
  out.print(",\"noise\":");    out.print(noise);
  out.print(",\"motion\":");   out.print(motion ? 1 : 0);
  out.print(",\"occupied\":"); out.print(isOccupied() ? 1 : 0);
  out.print(",\"people\":");   out.print(peopleCount);
  out.print(",\"lights\":");   out.print(lightsOn ? 1 : 0);
  out.print(",\"fan\":");      out.print(fanOn ? 1 : 0);
  out.print(",\"window\":");   out.print(windowOpen ? 1 : 0);
  out.print(",\"buzzer\":");   out.print(buzzerOn ? 1 : 0);
  out.print(",\"auto\":");     out.print(autoMode ? 1 : 0);
  out.println("}");
}
