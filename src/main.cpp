// ============================================================================
//  BathFan — ESP8266 bathroom humidity-controlled exhaust fan
//  Sensor: SHT3x / SHT4x (I2C) · Fan: 4-pin PWM (server fan) via high-side switch
// ============================================================================
#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <ESP8266mDNS.h>
#include <ArduinoOTA.h>
#include <LittleFS.h>
#include <Wire.h>
#include <WiFiManager.h>
#include <time.h>
#include "config.h"
#include "settings.h"
#include "app.h"
#include "web.h"

App app;
static WiFiManager wm;
static WiFiManagerParameter pAdminPass("adminpass", "Admin password for BathFan (blank = no login)", "", 31);
static uint32_t lastSensor = 0, lastMinute = 0, lastSensorRetry = 0;
static bool netStarted = false;

// Baseline kept in RTC user memory: survives resets, crashes, OTA and the watchdog (not power loss).
// The first 128 bytes of RTC user memory are used by OTA, so start at block 32 (byte 128).
struct RtcState { uint32_t magic; float baseline; uint32_t check; };
static const uint32_t RTC_MAGIC = 0xBA7F0001;
static const uint32_t RTC_BLOCK = 32;

static void rtcSave(float baseline) {
  if (isnan(baseline)) return;
  RtcState s{RTC_MAGIC, baseline, 0};
  uint32_t b; memcpy(&b, &baseline, 4);
  s.check = RTC_MAGIC ^ b ^ 0x5A5A5A5A;
  ESP.rtcUserMemoryWrite(RTC_BLOCK, (uint32_t*)&s, sizeof(s));
}

static bool rtcLoad(float& baseline) {
  RtcState s;
  if (!ESP.rtcUserMemoryRead(RTC_BLOCK, (uint32_t*)&s, sizeof(s))) return false;
  uint32_t b; memcpy(&b, &s.baseline, 4);
  if (s.magic != RTC_MAGIC || s.check != (RTC_MAGIC ^ b ^ 0x5A5A5A5A)) return false;
  if (isnan(s.baseline) || s.baseline < 1 || s.baseline > 100) return false;
  baseline = s.baseline;
  return true;
}

float dewPoint(float tC, float rh) {
  if (rh <= 0) return NAN;
  const float a = 17.62f, b = 243.12f;
  float g = logf(rh / 100.0f) + a * tC / (b + tC);
  return b * g / (a - g);
}

uint32_t epochNow() {
  time_t t = time(nullptr);
  return t > 1700000000 ? (uint32_t)t : 0;
}

static void onPortalSave() {
  const char* p = pAdminPass.getValue();
  if (p && *p) {
    strlcpy(settings.adminPass, p, sizeof(settings.adminPass));
    settingsSave();
  }
}

static void startNetworkServices() {
  if (netStarted) return;
  netStarted = true;
  configTime(TZ_INFO, NTP_SERVER_1, NTP_SERVER_2);
  MDNS.begin(settings.hostname);
  MDNS.addService("http", "tcp", 80);
  ArduinoOTA.setHostname(settings.hostname);
  if (settings.adminPass[0]) ArduinoOTA.setPassword(settings.adminPass);
  ArduinoOTA.onStart([] { app.fan.setDuty(0, false); });   // fan off during flashing
  ArduinoOTA.begin();
  webBegin();
  Serial.printf("[net] %s  http://%s.local/  (%s)\n", WiFi.localIP().toString().c_str(),
                settings.hostname, WiFi.SSID().c_str());
}

static void readSensor() {
  float t, rh;
  if (app.sensor.type() != HumSensor::NONE && app.sensor.read(t, rh)) {
    t += settings.tempOffset;
    rh = constrain(rh + settings.rhOffset, 0.0f, 100.0f);
    if (!app.sensorOk || isnan(app.rh)) { app.rh = rh; app.tempC = t; }
    else {
      app.rh    += SENSOR_EMA_ALPHA * (rh - app.rh);
      app.tempC += SENSOR_EMA_ALPHA * (t - app.tempC);
    }
    app.sensorOk = true;
    app.sensorFails = 0;
  } else {
    app.sensorErrors++;
    if (++app.sensorFails >= SENSOR_FAIL_LIMIT) app.sensorOk = false;
  }
  app.ctrl.update(app.rh, app.tempC, app.sensorOk);
}

static void recordMinute() {
  app.ctrl.minuteTick();
  rtcSave(app.ctrl.baseline());
  HistSample h;
  h.rh10     = app.sensorOk ? (uint16_t)roundf(app.rh * 10) : 0;
  h.t10      = app.sensorOk ? (int16_t)roundf(app.tempC * 10) : 0;
  h.duty     = app.fan.duty();
  h.rpm100   = (uint8_t)min<uint32_t>((app.fan.rpm() + 50) / 100, 255);
  float b    = app.ctrl.baseline();
  h.baseline = isnan(b) ? 0 : (uint8_t)roundf(b);
  h.state    = app.ctrl.state();
  app.history.push(h, epochNow());
}

void setup() {
  // Fan off as early as possible
  pinMode(PIN_FAN_POWER, OUTPUT);
  digitalWrite(PIN_FAN_POWER, LOW);
  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, HIGH);

  Serial.begin(115200);
  Serial.printf("\n\n%s v%s\n", FW_NAME, FW_VERSION);
  Serial.printf("[boot] reset reason: %s\n", ESP.getResetReason().c_str());

  if (!LittleFS.begin()) { LittleFS.format(); LittleFS.begin(); }
  if (!settingsLoad()) Serial.println("[cfg] defaults");

  app.fan.begin();
  app.fan.setDuty(0, false);
  app.events.begin();
  app.ctrl.begin(&app.fan, &app.events);
  {
    float b;
    if (rtcLoad(b)) { app.ctrl.seedBaseline(b); Serial.printf("[boot] baseline %.1f %% restored\n", b); }
    else Serial.println("[boot] no saved baseline (power-on)");
  }

  if (app.sensor.begin()) Serial.printf("[sensor] %s\n", app.sensor.typeName());
  else Serial.printf("[sensor] none found: %s\n", app.sensor.diag());

  // Wi-Fi: non-blocking portal so humidity control keeps running without Wi-Fi
  WiFi.mode(WIFI_STA);
  WiFi.hostname(settings.hostname);
  wm.setHostname(settings.hostname);
  wm.addParameter(&pAdminPass);
  wm.setSaveParamsCallback(onPortalSave);
  wm.setConfigPortalBlocking(false);
  wm.setConfigPortalTimeout(PORTAL_TIMEOUT_S);
  wm.setConnectTimeout(20);
  if (wm.autoConnect(AP_NAME)) startNetworkServices();
  else Serial.printf("[wifi] portal '%s' open at 192.168.4.1\n", AP_NAME);

  lastSensor = lastMinute = millis();
  readSensor();
}

void loop() {
  uint32_t now = millis();

  wm.process();
  if (!netStarted && WiFi.status() == WL_CONNECTED) startNetworkServices();
  // Router was down at boot and the portal timed out: keep retrying saved credentials
  static uint32_t lastWifiRetry = 0;
  if (!netStarted && !wm.getConfigPortalActive() && now - lastWifiRetry >= 60000) {
    lastWifiRetry = now;
    WiFi.begin();
  }
  if (netStarted) {
    webLoop();
    ArduinoOTA.handle();
    MDNS.update();
  }

  app.fan.loop();

  if (now - lastSensor >= SENSOR_INTERVAL_MS) {
    lastSensor = now;
    readSensor();
  }
  // Hot-plug / recovery: re-probe a missing or failed sensor every 30 s
  if (!app.sensorOk && now - lastSensorRetry >= 30000) {
    lastSensorRetry = now;
    if (app.sensor.begin()) Serial.printf("[sensor] %s detected\n", app.sensor.typeName());
    else Serial.printf("[sensor] retry: %s\n", app.sensor.diag());
  }
  if (now - lastMinute >= HISTORY_INTERVAL_S * 1000UL) {
    lastMinute += HISTORY_INTERVAL_S * 1000UL;
    recordMinute();
  }
  if (app.restartPending && (int32_t)(now - app.restartAt) >= 0) {
    app.fan.setDuty(0, false);
    ESP.restart();
  }
}
