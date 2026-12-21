#pragma once
#include <Arduino.h>
#include "config.h"

// ---- 24 h per-minute ring buffer in RAM ------------------------------------
struct __attribute__((packed)) HistSample {
  uint16_t rh10;      // RH × 10
  int16_t  t10;       // °C × 10
  uint8_t  duty;      // %
  uint8_t  rpm100;    // RPM / 100
  uint8_t  baseline;  // RH baseline (integer %)
  uint8_t  state;     // controller state
};

class History {
public:
  void       push(const HistSample& s, uint32_t epoch);
  uint16_t   count() const { return _count; }
  // i = 0 oldest .. count-1 newest
  const HistSample& at(uint16_t i) const;
  uint32_t   lastEpoch() const { return _lastEpoch; }
private:
  HistSample _buf[HISTORY_LEN];
  uint16_t   _head = 0, _count = 0;
  uint32_t   _lastEpoch = 0;
};

// ---- Shower events, persisted to LittleFS ----------------------------------
struct ShowerEvent {
  uint32_t start;        // epoch (0 if time not synced)
  uint16_t durationS;    // total fan run incl. overrun
  float    baseline;
  float    peak;
  uint16_t clearS;       // seconds from peak until "clear"
  char     trigger;      // 'r' rise, 'a' absolute
  char     end;          // 'n' normal, 'p' plateau, 'm' max runtime, 'u' user override, 's' sensor fault
};

class EventLog {
public:
  void     begin();
  void     add(const ShowerEvent& e);
  uint8_t  count() const { return _count; }
  const ShowerEvent& at(uint8_t i) const;   // 0 = newest
  uint32_t totalSinceBoot() const { return _sinceBoot; }
private:
  void     save();
  ShowerEvent _ev[EVENTS_MAX];
  uint8_t  _count = 0;
  uint32_t _sinceBoot = 0;
};
