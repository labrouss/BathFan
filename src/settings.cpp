#include "settings.h"
#include <LittleFS.h>
#include "config.h"

Settings settings;
static const char* SETTINGS_PATH = "/settings.json";

void settingsDefaults(Settings& s) {
  memset(&s, 0, sizeof(s));
  strlcpy(s.hostname, HOSTNAME_DEFAULT, sizeof(s.hostname));
  strlcpy(s.adminUser, "admin", sizeof(s.adminUser));
  s.adminPass[0] = 0;
  s.riseOn = 8;  s.riseOff = 5;  s.riseFull = 25;
  s.absOn = 75;  s.absHyst = 5;
  // duties tuned for the Delta PFC1212DE (very strong fan)
  s.minDuty = 20; s.maxDuty = 55; s.overrunDuty = 20; s.boostDuty = 100; s.manualDuty = 50;
  s.minRunMin = 5; s.overrunMin = 10; s.maxRunMin = 60; s.boostMin = 15;
  s.baselineWindowMin = 30; s.cooldownMin = 30;
  s.plateauDrop = 2; s.plateauMin = 15;
  s.rhOffset = 0; s.tempOffset = 0;
  s.minRpmAlarm = 300;
  s.kickStart = false;
}

void settingsToJson(JsonObject o) {
  o["hostname"] = settings.hostname;
  o["adminUser"] = settings.adminUser;
  o["adminPassSet"] = settings.adminPass[0] != 0;   // never expose the password
  o["riseOn"] = settings.riseOn;
  o["riseOff"] = settings.riseOff;
  o["riseFull"] = settings.riseFull;
  o["absOn"] = settings.absOn;
  o["absHyst"] = settings.absHyst;
  o["minDuty"] = settings.minDuty;
  o["maxDuty"] = settings.maxDuty;
  o["overrunDuty"] = settings.overrunDuty;
  o["boostDuty"] = settings.boostDuty;
  o["manualDuty"] = settings.manualDuty;
  o["minRunMin"] = settings.minRunMin;
  o["overrunMin"] = settings.overrunMin;
  o["maxRunMin"] = settings.maxRunMin;
  o["boostMin"] = settings.boostMin;
  o["baselineWindowMin"] = settings.baselineWindowMin;
  o["cooldownMin"] = settings.cooldownMin;
  o["plateauDrop"] = settings.plateauDrop;
  o["plateauMin"] = settings.plateauMin;
  o["rhOffset"] = settings.rhOffset;
  o["tempOffset"] = settings.tempOffset;
  o["minRpmAlarm"] = settings.minRpmAlarm;
  o["kickStart"] = settings.kickStart;
}

// ---- validation helpers ----------------------------------------------------
template <typename T>
static bool takeNum(JsonObjectConst o, const char* key, T& dst, float lo, float hi, String& err) {
  JsonVariantConst v = o[key];
  if (v.isNull()) return true;
  if (!v.is<float>() && !v.is<int>()) { err = String(key) + ": not a number"; return false; }
  float f = v.as<float>();
  if (f < lo || f > hi) { err = String(key) + ": must be " + String(lo, 0) + "–" + String(hi, 0); return false; }
  dst = (T)f;
  return true;
}

static bool takeStr(JsonObjectConst o, const char* key, char* dst, size_t len, bool allowEmpty, String& err) {
  JsonVariantConst v = o[key];
  if (v.isNull()) return true;
  const char* s = v.as<const char*>();
  if (!s) { err = String(key) + ": not text"; return false; }
  if (!allowEmpty && !*s) { err = String(key) + ": required"; return false; }
  if (strlen(s) >= len) { err = String(key) + ": too long"; return false; }
  strlcpy(dst, s, len);
  return true;
}

String settingsFromJson(JsonObjectConst o) {
  Settings n = settings;   // edit a copy, commit only if everything validates
  String err;
  bool ok =
    takeStr(o, "hostname", n.hostname, sizeof(n.hostname), false, err) &&
    takeStr(o, "adminUser", n.adminUser, sizeof(n.adminUser), false, err) &&
    takeNum(o, "riseOn", n.riseOn, 2, 50, err) &&
    takeNum(o, "riseOff", n.riseOff, 0, 40, err) &&
    takeNum(o, "riseFull", n.riseFull, 3, 80, err) &&
    takeNum(o, "absOn", n.absOn, 40, 100, err) &&
    takeNum(o, "absHyst", n.absHyst, 1, 30, err) &&
    takeNum(o, "minDuty", n.minDuty, 1, 100, err) &&
    takeNum(o, "maxDuty", n.maxDuty, 1, 100, err) &&
    takeNum(o, "overrunDuty", n.overrunDuty, 1, 100, err) &&
    takeNum(o, "boostDuty", n.boostDuty, 1, 100, err) &&
    takeNum(o, "manualDuty", n.manualDuty, 1, 100, err) &&
    takeNum(o, "minRunMin", n.minRunMin, 0, 120, err) &&
    takeNum(o, "overrunMin", n.overrunMin, 0, 120, err) &&
    takeNum(o, "maxRunMin", n.maxRunMin, 5, 480, err) &&
    takeNum(o, "boostMin", n.boostMin, 1, 240, err) &&
    takeNum(o, "baselineWindowMin", n.baselineWindowMin, 5, 60, err) &&
    takeNum(o, "cooldownMin", n.cooldownMin, 0, 240, err) &&
    takeNum(o, "plateauDrop", n.plateauDrop, 0, 20, err) &&
    takeNum(o, "plateauMin", n.plateauMin, 5, 55, err) &&
    takeNum(o, "rhOffset", n.rhOffset, -20, 20, err) &&
    takeNum(o, "tempOffset", n.tempOffset, -10, 10, err) &&
    takeNum(o, "minRpmAlarm", n.minRpmAlarm, 0, 20000, err);
  if (!ok) return err;

  if (!o["kickStart"].isNull()) n.kickStart = o["kickStart"].as<bool>();

  // adminPass: only changed when the key is present; "" disables login
  if (!o["adminPass"].isNull()) {
    if (!takeStr(o, "adminPass", n.adminPass, sizeof(n.adminPass), true, err)) return err;
  }

  if (n.riseOff >= n.riseOn)  return "riseOff must be lower than riseOn";
  if (n.riseFull <= n.riseOn) return "riseFull must be higher than riseOn";
  if (n.minDuty > n.maxDuty)  return "minDuty must not exceed maxDuty";
  if (n.minRunMin >= n.maxRunMin) return "minRunMin must be lower than maxRunMin";

  settings = n;
  return "";
}

bool settingsLoad() {
  settingsDefaults(settings);
  File f = LittleFS.open(SETTINGS_PATH, "r");
  if (!f) return false;
  JsonDocument doc;
  DeserializationError e = deserializeJson(doc, f);
  f.close();
  if (e) return false;
  JsonObjectConst o = doc.as<JsonObjectConst>();
  String err = settingsFromJson(o);
  if (err.length()) {               // corrupt / out-of-range file: fall back to defaults
    settingsDefaults(settings);
    return false;
  }
  return true;
}

bool settingsSave() {
  JsonDocument doc;
  JsonObject o = doc.to<JsonObject>();
  settingsToJson(o);
  o.remove("adminPassSet");
  o["adminPass"] = settings.adminPass;
  File f = LittleFS.open(SETTINGS_PATH, "w");
  if (!f) return false;
  serializeJson(doc, f);
  f.close();
  return true;
}
