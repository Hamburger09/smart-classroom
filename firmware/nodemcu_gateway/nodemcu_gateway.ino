// Smart Classroom Energy Saver - NodeMCU ESP8266 (Wi-Fi gateway)
// Connects the Arduino UNO (edge device) to Firebase Realtime Database (cloud).
//
//   UNO  --serial JSON line every 2 s-->  NodeMCU  --> classroom/status   (live values)
//                                                  --> classroom/history  (one reading per minute)
//   Dashboard --> classroom/commands/last   {cmd:"LIGHT:1"}  --> NodeMCU --> UNO
//   Dashboard --> classroom/camera          {people:2,ts:..} --> NodeMCU --> UNO ("PEOPLE:2")
//   Commands are checked every 0.7 s and the camera count every 3 s, all over ONE
//   secure connection - the ESP8266 does not have enough memory for two.
//
// Wiring (same as tests/10_link_uno):
//   UNO D11 (TX) -> 1k -> NodeMCU D5, and the same point -> 2k -> GND  (5 V -> 3.3 V)
//   NodeMCU D6 (TX) -> UNO D10 (RX)
//   NodeMCU GND -> UNO GND
//
// Board: NodeMCU 1.0 (ESP-12E Module). Serial Monitor 115200 baud.
// Library: "Firebase Arduino Client Library for ESP8266 and ESP32" by Mobizt
//          (Library Manager, include name Firebase_ESP_Client)
// Copy secrets.example.h to secrets.h and fill it in before uploading.

#include <ESP8266WiFi.h>
#include <SoftwareSerial.h>
#include <Firebase_ESP_Client.h>
#include "secrets.h"

// ---------- settings ----------
const unsigned long HISTORY_INTERVAL = 60000;  // dashboard charts expect one reading per minute
const unsigned long RETRY_INTERVAL = 800;      // resend a command if the UNO did not confirm it
const int MAX_TRIES = 4;
const unsigned long CAMERA_INTERVAL = 3000;    // how often the camera count is read
const unsigned long COMMAND_INTERVAL = 700;    // how often new dashboard commands are checked

// ---------- objects ----------
SoftwareSerial unoSerial;
FirebaseData fbdo;  // the one connection to Firebase, used for everything
FirebaseAuth auth;
FirebaseConfig config;

// ---------- state ----------
char lineBuffer[256];  // one JSON line from the UNO
int lineLength = 0;

unsigned long lastHistory = 0;
unsigned long lastCameraCheck = 0;
double lastCameraTs = 0;  // time of the last camera count passed to the UNO
unsigned long lastCommandCheck = 0;
double lastCommandTs = -1;  // time of the last dashboard command (-1 = not read yet)

// the command we are waiting for the UNO to confirm
String pendingCommand = "";
String pendingField = "";  // which status field shows the result, e.g. "lights"
int pendingValue = 0;
int pendingTries = 0;
unsigned long pendingSentAt = 0;

void setup() {
  Serial.begin(115200);
  // a bigger receive buffer (256 bytes) so a whole status line fits while
  // the NodeMCU is busy talking to Firebase
  unoSerial.begin(9600, SWSERIAL_8N1, D5, D6, false, 256);
  delay(200);
  Serial.println();
  Serial.println("Smart Classroom NodeMCU gateway");

  connectWiFi();

  config.api_key = FIREBASE_API_KEY;
  config.database_url = FIREBASE_DATABASE_URL;
  auth.user.email = DEVICE_EMAIL;
  auth.user.password = DEVICE_PASSWORD;

  // SSL buffer sizes recommended by the library for the ESP8266
  fbdo.setBSSLBufferSize(4096, 1024);
  fbdo.setResponseSize(1024);

  Firebase.reconnectNetwork(true);
  Firebase.begin(&config, &auth);
  Serial.println("Signing in to Firebase...");
}

void loop() {
  readUno();
  retryPendingCommand();

  // Firebase.ready() refreshes the login token; nothing works until it is true
  if (!Firebase.ready()) return;

  readCommands();
  readCamera();
}

// ---------- Wi-Fi ----------

void connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Connecting to Wi-Fi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
    while (unoSerial.available() > 0) unoSerial.read();  // nothing to upload to yet
  }
  Serial.println();
  Serial.print("Wi-Fi connected, IP: ");
  Serial.println(WiFi.localIP());
}

// ---------- UNO -> Firebase ----------

// collect characters until a newline, then handle the whole line
void readUno() {
  while (unoSerial.available() > 0) {
    char c = unoSerial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      lineBuffer[lineLength] = '\0';
      if (lineLength > 0) handleUnoLine(lineBuffer);
      lineLength = 0;
    } else if (lineLength < (int)sizeof(lineBuffer) - 1) {
      lineBuffer[lineLength++] = c;
    }
  }
}

void handleUnoLine(const char *line) {
  // only status lines are JSON; ignore anything else (e.g. "UNO ready")
  int len = strlen(line);
  if (line[0] != '{' || line[len - 1] != '}') return;

  FirebaseJson status;
  if (!status.setJsonData(line)) return;

  FirebaseJsonData field;
  status.get(field, "temp");
  if (!field.success) return;  // broken line (characters lost on the wire)

  checkPendingCommand(status);

  if (!Firebase.ready()) return;

  // live values: Firebase fills in the server time for "updatedAt"
  status.set("updatedAt/.sv", "timestamp");
  if (!Firebase.RTDB.setJSON(&fbdo, "/classroom/status", &status)) {
    Serial.print("Status upload failed: ");
    Serial.println(fbdo.errorReason());
    return;
  }

  // history for the charts and the analysis, once per minute
  if (lastHistory == 0 || millis() - lastHistory >= HISTORY_INTERVAL) {
    status.remove("updatedAt");
    status.set("ts/.sv", "timestamp");
    if (Firebase.RTDB.pushJSON(&fbdo, "/classroom/history", &status)) {
      lastHistory = millis();
      Serial.println("History reading saved");
    } else {
      Serial.print("History upload failed: ");
      Serial.println(fbdo.errorReason());
    }
  }
}

// ---------- Firebase -> UNO ----------

// the dashboard writes {cmd:"LIGHT:1", by:..., ts:...} to classroom/commands/last.
// A different "ts" means a new button press.
void readCommands() {
  if (millis() - lastCommandCheck < COMMAND_INTERVAL) return;
  lastCommandCheck = millis();

  if (!Firebase.RTDB.getJSON(&fbdo, "/classroom/commands/last")) {
    if (fbdo.httpCode() != 200) {
      Serial.print("Command read failed: ");
      Serial.println(fbdo.errorReason());
    }
    return;
  }
  FirebaseJson &json = fbdo.to<FirebaseJson>();
  FirebaseJsonData cmd, ts;
  json.get(cmd, "cmd");
  json.get(ts, "ts");
  if (!cmd.success || !ts.success) return;

  double time = ts.doubleValue;
  if (lastCommandTs < 0) {
    // first read after start-up: this is an OLD command, so do not replay it
    lastCommandTs = time;
    Serial.println("Listening for dashboard commands");
    return;
  }
  if (time == lastCommandTs) return;  // nothing new
  lastCommandTs = time;
  startCommand(cmd.stringValue);
}

// people count from the dashboard's camera (classroom/camera)
void readCamera() {
  if (millis() - lastCameraCheck < CAMERA_INTERVAL) return;
  lastCameraCheck = millis();

  if (!Firebase.RTDB.getJSON(&fbdo, "/classroom/camera")) return;  // not there yet
  FirebaseJson &json = fbdo.to<FirebaseJson>();
  FirebaseJsonData people, ts;
  json.get(people, "people");
  json.get(ts, "ts");
  if (!people.success || !ts.success) return;

  // only pass on new counts. When the camera is switched off "ts" stops changing,
  // nothing more is sent, and the UNO stops trusting the old count after 10 s.
  double time = ts.doubleValue;
  if (time == lastCameraTs) return;
  if (lastCameraTs == 0) {  // first read after start-up may be an old value
    lastCameraTs = time;
    return;
  }
  lastCameraTs = time;
  // camera count is only an input for the UNO, no confirmation needed
  sendToUno("PEOPLE:" + String(people.intValue));
}

void sendToUno(const String &command) {
  unoSerial.print(command);
  unoSerial.print('\n');
  Serial.print("-> UNO: ");
  Serial.println(command);
}

// ---------- making sure the UNO got the command ----------
// The UNO uses SoftwareSerial, which cannot receive while it is sending its
// status line, so a command can get lost. Commands are "set" commands
// (LIGHT:1 means on, not toggle), so sending one again is always safe.

void startCommand(const String &command) {
  int colon = command.indexOf(':');
  if (colon < 1) return;
  String name = command.substring(0, colon);
  int value = command.substring(colon + 1).toInt();

  // command name -> the status field the UNO reports back
  String field;
  if (name == "LIGHT") field = "lights";
  else if (name == "FAN") field = "fan";
  else if (name == "WINDOW") field = "window";
  else if (name == "BUZZER") field = "buzzer";
  else if (name == "AUTO") field = "auto";
  else return;  // unknown command, do not pass it on

  pendingCommand = command;
  pendingField = field;
  pendingValue = value;
  pendingTries = 1;
  pendingSentAt = millis();
  sendToUno(command);
}

void retryPendingCommand() {
  if (pendingCommand == "") return;
  if (millis() - pendingSentAt < RETRY_INTERVAL) return;

  if (pendingTries >= MAX_TRIES) {
    Serial.print("UNO did not confirm ");
    Serial.println(pendingCommand);
    pendingCommand = "";
    return;
  }
  pendingTries++;
  pendingSentAt = millis();
  sendToUno(pendingCommand);
}

void checkPendingCommand(FirebaseJson &status) {
  if (pendingCommand == "") return;
  FirebaseJsonData field;
  status.get(field, pendingField);
  if (field.success && field.intValue == pendingValue) {
    Serial.print("UNO confirmed ");
    Serial.println(pendingCommand);
    pendingCommand = "";
  }
}
