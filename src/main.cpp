#include "secrets.h"

#include <Adafruit_SSD1306.h>
#include <Arduino.h>
#include <ArduinoOTA.h>
#include <BlynkSimpleEsp8266.h>
#include <ESP8266HTTPClient.h>
#include <ESP8266WiFi.h>
#include <WiFiClientSecure.h>

#include "stable_input.h"
#include "tune.h"

const uint8_t FLOAT_PIN = D6;
const uint8_t BUZZER_PIN = D5;
const uint8_t OLED_ADDRESSES[] = {0x3C, 0x3D};
// D6 sits on an external 5V divider (see README): the float closes when the tank runs low, which reads HIGH.
const int PIN_LEVEL_WHEN_WATER_LOW = HIGH;

const unsigned long LEVEL_HOLD_MS = 5000;
const unsigned long BRIGHT_AFTER_CHANGE_MS = 30UL * 60 * 1000;
const int BRIGHT_MINUTES_EACH_HOUR = 2;
const unsigned long EMPTY_BEEPS_MS = 10000;
const unsigned long EMPTY_BEEP_MS = 500;
const Note FULL_NOTES[] = {{1047, 100}, {0, 60}, {1319, 160}};
const Tune FULL_TUNE{FULL_NOTES, sizeof FULL_NOTES / sizeof FULL_NOTES[0], 1};
const unsigned long SMS_RETRY_MS = 30000;
const unsigned long WIFI_RETRY_MS = 60000;

Adafruit_SSD1306 display(128, 64, &Wire, -1);
uint8_t oledAddress = OLED_ADDRESSES[0];
StableInput waterLow(false, LEVEL_HOLD_MS);
unsigned long levelChangedAtMs = 0;
unsigned long lastSmsAttemptMs = 0;
bool isSmsPending = false;
const Note* playingNote = &SILENCE;

bool readWaterLow() { return digitalRead(FLOAT_PIN) == PIN_LEVEL_WHEN_WATER_LOW; }

const char* levelLabel() { return waterLow.value() ? "LOW" : "ABOVE LOW"; }

const char* const TIMEZONE = "EAT-3";
const time_t EARLIEST_SYNCED_TIME = 1600000000;

bool isOnline = false;
bool isScreenBright = true;
bool isOtaStarted = false;
unsigned long offlineSinceMs = 0;
time_t drawnMinute = 0;

String clockText() {
  const time_t now = time(nullptr);
  if (now < EARLIEST_SYNCED_TIME) return "--:--";
  char text[6];
  strftime(text, sizeof text, "%H:%M", localtime(&now));
  return text;
}

bool isTopOfHour() {
  const time_t now = time(nullptr);
  return now >= EARLIEST_SYNCED_TIME && localtime(&now)->tm_min < BRIGHT_MINUTES_EACH_HOUR;
}

bool isOledAt(uint8_t address) {
  Wire.beginTransmission(address);
  return Wire.endTransmission() == 0;
}

void connectOled() {
  for (const uint8_t candidate : OLED_ADDRESSES) {
    if (isOledAt(candidate)) oledAddress = candidate;
  }
  display.begin(SSD1306_SWITCHCAPVCC, oledAddress);
  display.setTextColor(SSD1306_WHITE);
  Serial.printf("oled: using address 0x%02X, answering: %s\n", oledAddress, isOledAt(oledAddress) ? "yes" : "no");
}

void drawScreen() {
  // This panel has been seen answering on either address, and a frozen screen is the only symptom when it moves.
  if (!isOledAt(oledAddress)) connectOled();
  display.clearDisplay();
  // The panel's top 16 rows are yellow and the rest blue, so the level and status stay inside the yellow band.
  // Small text keeps the 9-character level label clear of the status on the right.
  display.setTextSize(1);
  display.setCursor(0, 4);
  display.print(levelLabel());
  display.setCursor(86, 4);
  display.print(isOnline ? "ONLINE" : "OFFLINE");
  display.setTextSize(4);
  display.setCursor(4, 26);
  display.print(clockText());
  display.display();
  Serial.printf("screen: %s %s %s\n", levelLabel(), isOnline ? "ONLINE" : "OFFLINE", clockText().c_str());
}

void showLevel() {
  drawScreen();
  digitalWrite(LED_BUILTIN, waterLow.value() ? LOW : HIGH);
  Blynk.virtualWrite(V1, levelLabel());
  Serial.printf("water level: %s\n", levelLabel());
}

bool sendLowWaterSms() {
  BearSSL::WiFiClientSecure client;
  // shortcut: server certificate is not validated, pin the Africa's Talking CA if this key guards more than SMS credit
  client.setInsecure();
  HTTPClient http;
  http.setTimeout(10000);
  if (!http.begin(client, AT_SMS_URL)) return false;
  http.addHeader("apiKey", AT_API_KEY);
  http.addHeader("Content-Type", "application/x-www-form-urlencoded");
  http.addHeader("Accept", "application/json");
  String recipients = SMS_TO_DIGITS;
  recipients.replace(" ", "");
  recipients.replace(",", "%2C%2B");
  const int status = http.POST("username=" AT_USERNAME "&to=%2B" + recipients + "&message=Water+tank+is+LOW");
  const String response = http.getString();
  Serial.printf("%s sms status %d: %s\n", clockText().c_str(), status, response.c_str());
  http.end();
  // Africa's Talking answers 201 even when every recipient is rejected, so only a per-recipient Success counts.
  return status == 201 && response.indexOf("\"status\":\"Success\"") >= 0;
}

void onLevelChanged() {
  levelChangedAtMs = millis();
  isSmsPending = waterLow.value();
  lastSmsAttemptMs = millis() - SMS_RETRY_MS;
  showLevel();
}

BLYNK_CONNECTED() {
  Serial.println("blynk connected");
  Blynk.virtualWrite(V1, levelLabel());
}

void setup() {
  Serial.begin(115200);
  // No internal pull-up: it would fight the 20k pull-down and leave an open switch at an undefined voltage.
  pinMode(FLOAT_PIN, INPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(LED_BUILTIN, OUTPUT);

  Serial.printf("\nboot: %s\n", ESP.getResetReason().c_str());
  Wire.begin();
  connectOled();

  static const WiFiEventHandler onGotIp = WiFi.onStationModeGotIP(
      [](const WiFiEventStationModeGotIP& event) { Serial.printf("wifi connected: %s\n", event.ip.toString().c_str()); });
  static const WiFiEventHandler onDisconnected = WiFi.onStationModeDisconnected(
      [](const WiFiEventStationModeDisconnected& event) { Serial.printf("wifi disconnected: reason %d\n", event.reason); });
  configTime(TIMEZONE, "pool.ntp.org");
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Blynk.config(BLYNK_AUTH_TOKEN);

  ArduinoOTA.setHostname("water-level");
  ArduinoOTA.setPassword(OTA_PASSWORD);
  ArduinoOTA.onStart([]() {
    noTone(BUZZER_PIN);
    digitalWrite(BUZZER_PIN, LOW);
  });

  waterLow = StableInput(readWaterLow(), LEVEL_HOLD_MS);
  onLevelChanged();
}

void loop() {
  Blynk.run();
  ArduinoOTA.handle();

  const bool isOnlineNow = WiFi.status() == WL_CONNECTED;
  const time_t minuteNow = time(nullptr) / 60;
  if (isOnlineNow != isOnline || minuteNow != drawnMinute) {
    if (isOnlineNow != isOnline && !isOnlineNow) offlineSinceMs = millis();
    isOnline = isOnlineNow;
    // The update listener announces itself on the network, so it can only start once Wi-Fi is up.
    if (isOnline && !isOtaStarted) {
      ArduinoOTA.begin();
      isOtaStarted = true;
    }
    drawnMinute = minuteNow;
    drawScreen();
  }

  // The SDK's own auto-reconnect can give up for good (e.g. after the router reboots on another channel).
  if (!isOnline && millis() - offlineSinceMs >= WIFI_RETRY_MS) {
    offlineSinceMs = millis();
    Serial.println("wifi: still offline, restarting connection");
    WiFi.disconnect();
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  }

  const bool wasLow = waterLow.value();
  waterLow.update(readWaterLow(), millis());
  if (waterLow.value() != wasLow) onLevelChanged();

  const bool shouldBeBright = millis() - levelChangedAtMs < BRIGHT_AFTER_CHANGE_MS || isTopOfHour();
  if (shouldBeBright != isScreenBright) {
    isScreenBright = shouldBeBright;
    display.dim(!isScreenBright);
  }

  const unsigned long sinceChangeMs = millis() - levelChangedAtMs;
  if (waterLow.value()) {
    digitalWrite(BUZZER_PIN, sinceChangeMs < EMPTY_BEEPS_MS && sinceChangeMs / EMPTY_BEEP_MS % 2 == 0);
  } else {
    const Note& note = noteAt(FULL_TUNE, sinceChangeMs);
    if (&note != playingNote) {
      playingNote = &note;
      if (note.hz > 0) {
        tone(BUZZER_PIN, note.hz);
      } else {
        noTone(BUZZER_PIN);
      }
    }
  }

  // Sending blocks the loop for seconds, which would freeze the buzzer mid-beep, so it waits for the beeps to end.
  const bool areBeepsFinished = sinceChangeMs >= EMPTY_BEEPS_MS;
  if (isSmsPending && areBeepsFinished && WiFi.status() == WL_CONNECTED && millis() - lastSmsAttemptMs >= SMS_RETRY_MS) {
    lastSmsAttemptMs = millis();
    isSmsPending = !sendLowWaterSms();
  }
}
