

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
const int LIGHT_GAP = 80;             // lights go off again only above LIGHT_DARK + LIGHT_GAP
const float TEMP_FAN = 25.0;          // fan on at/above this temperature (C)
const float TEMP_GAP = 1.0;           // fan goes off again only below TEMP_FAN - TEMP_GAP
const float TEMP_WINDOW = 28.0;       // window opens at/above this temperature
const float HUMIDITY_WINDOW = 60.0;   // ...or at/above this humidity (%)
const int NOISE_LOUD = 20;           // noise alert level
const unsigned long MOTION_HOLD = 30000;   // room counts as occupied 30 s after last motion
const unsigned long CAMERA_HOLD = 30000;  // room counts as occupied 30 s after the camera last saw someone
const unsigned long REPORT_INTERVAL = 2000;
const unsigned long NOISE_BEEP_GAP = 10000;
const unsigned long SERVO_MOVE_TIME = 700;  // time the servo needs to reach its angle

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
bool motionSeen = false;      // no motion yet since power-up
int servoAngle = -1;          // angle last sent to the servo (-1 = not moved yet)

unsigned long lastMotionTime = 0;
unsigned long lastPersonSeen = 0;
bool personSeen = false;      // camera has not seen anyone yet
unsigned long lastReport = 0;
unsigned long lastNoiseBeep = 0;
unsigned long servoMovedAt = 0;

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
    motionSeen = true;
  }

  // switch the servo signal off once it has moved, so it does not twitch
  // every time SoftwareSerial blocks interrupts while sending
  if (windowServo.attached() && millis() - servoMovedAt > SERVO_MOVE_TIME) {
    windowServo.detach();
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
  // motionSeen stops the room counting as occupied for the first 30 s after power-up
  bool recentMotion = motionSeen && millis() - lastMotionTime < MOTION_HOLD;
  bool cameraSeesPeople = personSeen && millis() - lastPersonSeen < CAMERA_HOLD;
  return recentMotion || cameraSeesPeople;
}

// ---------- automation ----------

void runAutomation() {
  bool occupied = isOccupied();

  // hysteresis: different on and off levels, so the lights do not flicker when
  // the LEDs shine on the photoresistor, and the fan does not keep switching
  // when the temperature sits right at the threshold
  if (!occupied) {
    lightsOn = false;
  } else if (light < LIGHT_DARK) {
    lightsOn = true;
  } else if (light > LIGHT_DARK + LIGHT_GAP) {
    lightsOn = false;
  }

  if (!occupied) {
    fanOn = false;
  } else if (temperature >= TEMP_FAN) {
    fanOn = true;
  } else if (temperature < TEMP_FAN - TEMP_GAP) {
    fanOn = false;
  }
  windowOpen = temperature >= TEMP_WINDOW || humidity >= HUMIDITY_WINDOW;

  // short warning beep when the class is too loud (not more than once per 10 s).
  // Skipped while the alarm is on, otherwise the beep would replace the alarm tone
  // and the alarm would go silent after 300 ms.
  if (!buzzerOn && occupied && noise > NOISE_LOUD && millis() - lastNoiseBeep > NOISE_BEEP_GAP) {
    tone(BUZZER_PIN, 1500, 300);
    lastNoiseBeep = millis();
  }
}

// ---------- actuators ----------

void applyOutputs() {
  digitalWrite(LIGHT_PIN, lightsOn ? HIGH : LOW);

  // only move the servo when the window state changes
  int angle = windowOpen ? WINDOW_OPEN : WINDOW_CLOSED;
  if (angle != servoAngle) {
    windowServo.attach(SERVO_PIN);
    windowServo.write(angle);
    servoAngle = angle;
    servoMovedAt = millis();
  }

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
    // remember WHEN someone was last seen. A single frame with 0 people, or a
    // lost message, then no longer turns the lights off straight away
    if (value > 0) {
      lastPersonSeen = millis();
      personSeen = true;
    }
    return;  // camera data is just an input, no need to answer
  }

  if (strcmp(name, "AUTO") == 0) {
    autoMode = value == 1;
    if (autoMode) runAutomation();  // take over straight away, not after up to 2 s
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
