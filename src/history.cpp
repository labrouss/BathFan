#include "history.h"
#include <LittleFS.h>
#include <ArduinoJson.h>

void History::push(const HistSample& s, uint32_t epoch) {
  _buf[_head] = s;
  _head = (_head + 1) % HISTORY_LEN;
  if (_count < HISTORY_LEN) _count++;
  _lastEpoch = epoch;
}

const HistSample& History::at(uint16_t i) const {
  uint16_t idx = (_head + HISTORY_LEN - _count + i) % HISTORY_LEN;
  return _buf[idx];
}

// ---------------------------------------------------------------------------
static const char* EVENTS_PATH = "/events.json";

void EventLog::begin() {
  _count = 0;
  File f = LittleFS.open(EVENTS_PATH, "r");
  if (!f) return;
  JsonDocument doc;
  if (deserializeJson(doc, f)) { f.close(); return; }
  f.close();
  for (JsonObjectConst o : doc.as<JsonArrayConst>()) {
    if (_count >= EVENTS_MAX) break;
    ShowerEvent& e = _ev[_count++];
    e.start     = o["s"] | 0UL;
    e.durationS = o["d"] | 0;
    e.baseline  = o["b"] | 0.0f;
    e.peak      = o["p"] | 0.0f;
    e.clearS    = o["c"] | 0;
    const char* tr = o["t"] | "r";
    const char* en = o["e"] | "n";
    e.trigger = tr[0];
    e.end     = en[0];
  }
}

void EventLog::add(const ShowerEvent& e) {
  // newest first
  uint8_t n = _count < EVENTS_MAX ? _count : EVENTS_MAX - 1;
  memmove(&_ev[1], &_ev[0], n * sizeof(ShowerEvent));
  _ev[0] = e;
  _count = n + 1;
  _sinceBoot++;
  save();
}

const ShowerEvent& EventLog::at(uint8_t i) const { return _ev[i]; }

void EventLog::save() {
  JsonDocument doc;
  JsonArray a = doc.to<JsonArray>();
  for (uint8_t i = 0; i < _count; i++) {
    const ShowerEvent& e = _ev[i];
    JsonObject o = a.add<JsonObject>();
    o["s"] = e.start;
    o["d"] = e.durationS;
    o["b"] = serialized(String(e.baseline, 1));
    o["p"] = serialized(String(e.peak, 1));
    o["c"] = e.clearS;
    char t[2] = {e.trigger, 0}, en[2] = {e.end, 0};
    o["t"] = t;
    o["e"] = en;
  }
  File f = LittleFS.open(EVENTS_PATH, "w");
  if (!f) return;
  serializeJson(doc, f);
  f.close();
}
