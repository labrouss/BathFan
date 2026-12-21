#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

struct Settings {
  char     hostname[32];
  char     adminUser[24];
  char     adminPass[32];      // empty = no login required

  // Trigger thresholds (RH percentage points)
  float    riseOn;             // start when RH >= baseline + riseOn
  float    riseOff;            // considered clear when RH <= baseline + riseOff
  float    riseFull;           // excess at which the fan reaches maxDuty
  float    absOn;              // absolute backstop: start when RH >= absOn
  float    absHyst;            // absolute clear: RH < absOn - absHyst

  // Fan duties (%)
  uint8_t  minDuty, maxDuty, overrunDuty, boostDuty, manualDuty;

  // Timers (minutes)
  uint16_t minRunMin, overrunMin, maxRunMin, boostMin, baselineWindowMin, cooldownMin;

  // Plateau stop: RH fell less than plateauDrop points in plateauMin minutes -> as dry as it gets
  float    plateauDrop;        // 0 = disabled
  uint16_t plateauMin;

  // Calibration
  float    rhOffset, tempOffset;

  // Fan health
  uint16_t minRpmAlarm;        // RPM below this while running = fault (needs tach)
  bool     kickStart;          // full-speed spin-up before dropping to target
};

extern Settings settings;

void   settingsDefaults(Settings& s);
bool   settingsLoad();
bool   settingsSave();
void   settingsToJson(JsonObject o);
String settingsFromJson(JsonObjectConst o);   // "" on success, else error text
