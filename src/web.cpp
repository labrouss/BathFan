#include "web.h"
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <ESP8266HTTPUpdateServer.h>
#include <ArduinoJson.h>
#include "app.h"
#include "settings.h"
#include "config.h"
#include "webui.h"

static ESP8266WebServer server(80);
static ESP8266HTTPUpdateServer updater;

// ---- helpers ---------------------------------------------------------------
static bool requireAuth() {
  if (!settings.adminPass[0]) return true;
  if (server.authenticate(settings.adminUser, settings.adminPass)) return true;
  server.requestAuthentication(BASIC_AUTH, FW_NAME);
  return false;
}

static void sendJson(int code, JsonDocument& doc) {
  String out;
  serializeJson(doc, out);
  server.sendHeader("Cache-Control", "no-store");
  server.send(code, "application/json", out);
}

static void sendError(int code, const String& msg) {
  JsonDocument doc;
  doc["error"] = msg;
  sendJson(code, doc);
}

static bool parseBody(JsonDocument& doc) {
  if (!server.hasArg("plain")) { sendError(400, "missing JSON body"); return false; }
  if (deserializeJson(doc, server.arg("plain"))) { sendError(400, "invalid JSON"); return false; }
  return true;
}

static float r1(float v) { return roundf(v * 10) / 10; }

// ---- handlers --------------------------------------------------------------
static void handleStatus() {
  JsonDocument doc;
  doc["fw"] = FW_VERSION;
  doc["hostname"] = settings.hostname;
  doc["ip"] = WiFi.localIP().toString();
  doc["rssi"] = WiFi.RSSI();
  doc["uptime"] = millis() / 1000;
  doc["time"] = epochNow();
  doc["heap"] = ESP.getFreeHeap();
  doc["resetReason"] = ESP.getResetReason();

  JsonObject s = doc["sensor"].to<JsonObject>();
  s["ok"] = app.sensorOk;
  s["type"] = app.sensor.typeName();
  s["errors"] = app.sensorErrors;
  s["diag"] = app.sensor.diag();
  if (app.sensorOk) {
    s["rh"] = r1(app.rh);
    s["t"] = r1(app.tempC);
    s["dew"] = r1(dewPoint(app.tempC, app.rh));
  }
  float b = app.ctrl.baseline();
  if (!isnan(b)) { doc["baseline"] = r1(b); doc["excess"] = r1(app.ctrl.excess()); }
  else { doc["baseline"] = nullptr; doc["excess"] = nullptr; }

  doc["mode"] = modeName(app.ctrl.mode());
  doc["state"] = stateName(app.ctrl.state());
  doc["boostRemaining"] = app.ctrl.boostRemainingS();
  doc["cooldownRemaining"] = app.ctrl.cooldownRemainingS();

  JsonObject f = doc["fan"].to<JsonObject>();
  f["duty"] = app.fan.duty();
  f["powered"] = app.fan.powered();
  f["rpm"] = app.fan.rpm();
  f["tach"] = app.fan.tachSeen();
  f["fault"] = app.ctrl.fanFault();
  f["runtimeTotal"] = app.fan.runtimeSeconds();

  JsonObject r = doc["run"].to<JsonObject>();
  r["seconds"] = app.ctrl.runSeconds();
  r["peak"] = r1(app.ctrl.runPeak());
  doc["showersSinceBoot"] = app.events.totalSinceBoot();
  sendJson(200, doc);
}

// Streamed in chunks: 1440 rows would not fit comfortably in one heap String
static void handleHistory() {
  uint16_t n = app.history.count();
  uint16_t want = n;
  if (server.hasArg("minutes")) {
    long m = server.arg("minutes").toInt();
    if (m > 0 && m < want) want = (uint16_t)m;
  }
  server.sendHeader("Cache-Control", "no-store");
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "application/json", "");
  String chunk;
  chunk.reserve(1100);
  chunk = "{\"interval\":" + String(HISTORY_INTERVAL_S) + ",\"end\":" + String(app.history.lastEpoch()) +
          ",\"fields\":[\"rh\",\"t\",\"duty\",\"rpm\",\"baseline\",\"state\"],\"data\":[";
  for (uint16_t i = n - want; i < n; i++) {
    const HistSample& h = app.history.at(i);
    if (i != n - want) chunk += ',';
    chunk += '['; chunk += String(h.rh10 / 10.0f, 1);
    chunk += ','; chunk += String(h.t10 / 10.0f, 1);
    chunk += ','; chunk += h.duty;
    chunk += ','; chunk += (uint32_t)h.rpm100 * 100;
    chunk += ','; chunk += h.baseline;
    chunk += ','; chunk += h.state;
    chunk += ']';
    if (chunk.length() > 1000) { server.sendContent(chunk); chunk = ""; }
  }
  chunk += "]}";
  server.sendContent(chunk);
  server.sendContent("");
}

static void handleEvents() {
  JsonDocument doc;
  JsonArray a = doc["events"].to<JsonArray>();
  for (uint8_t i = 0; i < app.events.count(); i++) {
    const ShowerEvent& e = app.events.at(i);
    JsonObject o = a.add<JsonObject>();
    o["start"] = e.start;
    o["duration"] = e.durationS;
    o["baseline"] = r1(e.baseline);
    o["peak"] = r1(e.peak);
    o["clear"] = e.clearS;
    char t[2] = {e.trigger, 0}, en[2] = {e.end, 0};
    o["trigger"] = t;
    o["end"] = en;
  }
  sendJson(200, doc);
}

static void handleSettingsGet() {
  if (!requireAuth()) return;
  JsonDocument doc;
  settingsToJson(doc.to<JsonObject>());
  sendJson(200, doc);
}

static void handleSettingsPost() {
  if (!requireAuth()) return;
  JsonDocument doc;
  if (!parseBody(doc)) return;
  String err = settingsFromJson(doc.as<JsonObjectConst>());
  if (err.length()) { sendError(400, err); return; }
  if (!settingsSave()) { sendError(500, "could not write settings"); return; }
  updater.updateCredentials(settings.adminUser, settings.adminPass);
  JsonDocument ok;
  ok["ok"] = true;
  sendJson(200, ok);
}

static void handleMode() {
  if (!requireAuth()) return;
  JsonDocument doc;
  if (!parseBody(doc)) return;
  const char* m = doc["mode"] | "";
  Mode mode;
  if (!modeFromName(m, mode)) { sendError(400, "mode must be auto, on, off or boost"); return; }
  app.ctrl.setMode(mode);
  app.ctrl.update(app.rh, app.tempC, app.sensorOk);   // apply immediately
  JsonDocument ok;
  ok["ok"] = true;
  ok["mode"] = modeName(app.ctrl.mode());
  sendJson(200, ok);
}

static void handleReboot() {
  if (!requireAuth()) return;
  JsonDocument ok; ok["ok"] = true; sendJson(200, ok);
  app.restartPending = true;
  app.restartAt = millis() + 500;
}

static void handleWifiReset() {
  if (!requireAuth()) return;
  JsonDocument ok; ok["ok"] = true; sendJson(200, ok);
  delay(200);
  WiFi.disconnect(true);   // erase stored credentials -> captive portal on next boot
  app.restartPending = true;
  app.restartAt = millis() + 500;
}

// Prometheus text exposition
static void handleMetrics() {
  String m;
  m.reserve(2000);
  auto g = [&](const char* name, const char* help, const char* type, const String& val) {
    m += "# HELP "; m += name; m += ' '; m += help; m += '\n';
    m += "# TYPE "; m += name; m += ' '; m += type; m += '\n';
    m += name; m += ' '; m += val; m += '\n';
  };
  g("bathfan_sensor_ok", "1 if the humidity sensor is responding", "gauge", String(app.sensorOk ? 1 : 0));
  if (app.sensorOk) {
    g("bathfan_humidity_percent", "Relative humidity (smoothed, calibrated)", "gauge", String(app.rh, 1));
    g("bathfan_temperature_celsius", "Temperature", "gauge", String(app.tempC, 1));
    g("bathfan_dew_point_celsius", "Dew point", "gauge", String(dewPoint(app.tempC, app.rh), 1));
  }
  if (!isnan(app.ctrl.baseline()))
    g("bathfan_humidity_baseline_percent", "Ambient RH baseline (rolling idle minimum)", "gauge", String(app.ctrl.baseline(), 1));
  g("bathfan_fan_duty_percent", "Fan PWM duty", "gauge", String(app.fan.duty()));
  g("bathfan_fan_rpm", "Fan speed from tach", "gauge", String(app.fan.rpm()));
  g("bathfan_fan_running", "1 if the fan is powered", "gauge", String(app.fan.powered() ? 1 : 0));
  g("bathfan_fan_fault", "1 if running below the RPM alarm threshold", "gauge", String(app.ctrl.fanFault() ? 1 : 0));
  g("bathfan_fan_runtime_seconds_total", "Fan run time since boot", "counter", String(app.fan.runtimeSeconds()));
  g("bathfan_showers_total", "Shower events since boot", "counter", String(app.events.totalSinceBoot()));
  g("bathfan_sensor_errors_total", "Failed sensor reads since boot", "counter", String(app.sensorErrors));

  m += "# HELP bathfan_state Controller state (one-hot)\n# TYPE bathfan_state gauge\n";
  for (uint8_t i = ST_IDLE; i <= ST_FAULT; i++) {
    m += "bathfan_state{state=\""; m += stateName((State)i); m += "\"} ";
    m += (app.ctrl.state() == i) ? "1\n" : "0\n";
  }
  m += "# HELP bathfan_mode Operating mode (one-hot)\n# TYPE bathfan_mode gauge\n";
  for (uint8_t i = MODE_AUTO; i <= MODE_BOOST; i++) {
    m += "bathfan_mode{mode=\""; m += modeName((Mode)i); m += "\"} ";
    m += (app.ctrl.mode() == i) ? "1\n" : "0\n";
  }
  g("bathfan_wifi_rssi_dbm", "Wi-Fi signal", "gauge", String(WiFi.RSSI()));
  g("bathfan_uptime_seconds", "Uptime", "gauge", String(millis() / 1000));
  g("bathfan_free_heap_bytes", "Free heap", "gauge", String(ESP.getFreeHeap()));
  m += "# HELP bathfan_build_info Firmware build\n# TYPE bathfan_build_info gauge\n";
  m += "bathfan_build_info{version=\"" FW_VERSION "\",sensor=\""; m += app.sensor.typeName();
  m += "\",reset_reason=\""; m += ESP.getResetReason(); m += "\"} 1\n";
  server.send(200, "text/plain; version=0.0.4", m);
}

// ---- setup -----------------------------------------------------------------
void webBegin() {
  server.on("/", HTTP_GET, [] { server.send_P(200, "text/html", INDEX_HTML); });
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/history", HTTP_GET, handleHistory);
  server.on("/api/events", HTTP_GET, handleEvents);
  server.on("/api/settings", HTTP_GET, handleSettingsGet);
  server.on("/api/settings", HTTP_POST, handleSettingsPost);
  server.on("/api/mode", HTTP_POST, handleMode);
  server.on("/api/reboot", HTTP_POST, handleReboot);
  server.on("/api/wifi/reset", HTTP_POST, handleWifiReset);
  server.on("/metrics", HTTP_GET, handleMetrics);
  server.onNotFound([] { sendError(404, "not found"); });
  updater.setup(&server, "/update", settings.adminUser, settings.adminPass);
  server.begin();
}

void webLoop() { server.handleClient(); }
