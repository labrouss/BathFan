#pragma once
#include <Arduino.h>
#include "fan.h"
#include "history.h"

enum Mode  : uint8_t { MODE_AUTO = 0, MODE_ON, MODE_OFF, MODE_BOOST };
enum State : uint8_t { ST_IDLE = 0, ST_RUNNING, ST_OVERRUN, ST_COOLDOWN, ST_MANUAL, ST_FAULT };

const char* modeName(Mode m);
const char* stateName(State s);
bool        modeFromName(const char* s, Mode& out);

class Controller {
public:
  void  begin(Fan* fan, EventLog* events);
  // called after every sensor read (valid=false on sensor fault)
  void  update(float rh, float tempC, bool valid);
  void  minuteTick();               // feeds the baseline window
  void  seedBaseline(float b);      // restore a baseline saved before a restart
  void  setMode(Mode m);

  Mode     mode() const { return _mode; }
  State    state() const { return _state; }
  float    baseline() const { return _baseline; }
  float    excess() const { return _rh - _baseline; }
  uint8_t  targetDuty() const { return _target; }
  bool     fanFault() const { return _fanFault; }
  uint32_t runSeconds() const;      // current run (0 if idle)
  float    runPeak() const { return _peak; }
  uint32_t boostRemainingS() const;
  uint32_t cooldownRemainingS() const;

private:
  void  startRun(char trigger, uint32_t now);
  void  finishRun(char endReason, uint32_t now);
  void  applyDuty(uint8_t pct);
  float baselineFromWindow() const;

  Fan*      _fan = nullptr;
  EventLog* _events = nullptr;
  Mode      _mode = MODE_AUTO;
  State     _state = ST_IDLE;
  float     _rh = 0, _t = 0;
  float     _baseline = NAN;
  uint8_t   _target = 0;
  bool      _fanFault = false;

  // run tracking
  uint32_t  _runStart = 0, _overrunStart = 0, _cooldownStart = 0, _boostUntil = 0;
  uint32_t  _peakAt = 0, _clearAt = 0;
  float     _peak = 0, _runBaseline = 0;
  char      _trigger = 'r';
  uint32_t  _runEpoch = 0;

  // baseline window: one RH value per idle minute
  float     _win[60];
  uint8_t   _winHead = 0, _winCount = 0;

  // last 60 minutes of RH (every minute, any state) for plateau detection
  float     _hist[60];
  uint8_t   _histHead = 0, _histCount = 0;
  bool      _plateau = false;          // current overrun was entered by the plateau rule
  bool      plateauReached(uint32_t runMs) const;
  void      rebaseline();
};
