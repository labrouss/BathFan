#include "controller.h"
#include "settings.h"
#include "config.h"
#include <time.h>

static const char* MODE_NAMES[]  = {"auto", "on", "off", "boost"};
static const char* STATE_NAMES[] = {"idle", "running", "overrun", "cooldown", "manual", "fault"};

const char* modeName(Mode m)   { return m <= MODE_BOOST ? MODE_NAMES[m] : "?"; }
const char* stateName(State s) { return s <= ST_FAULT ? STATE_NAMES[s] : "?"; }
bool modeFromName(const char* s, Mode& out) {
  for (uint8_t i = 0; i <= MODE_BOOST; i++)
    if (strcasecmp(s, MODE_NAMES[i]) == 0) { out = (Mode)i; return true; }
  return false;
}

static uint32_t epochNow() {
  time_t t = time(nullptr);
  return t > 1700000000 ? (uint32_t)t : 0;
}

void Controller::begin(Fan* fan, EventLog* events) {
  _fan = fan;
  _events = events;
}

// ---- baseline --------------------------------------------------------------
void Controller::seedBaseline(float b) {
  if (isnan(b) || b < 0 || b > 100) return;
  _baseline = b;
  _win[0] = b;
  _winHead = 1;
  _winCount = 1;
}

void Controller::minuteTick() {
  if (isnan(_baseline)) return;
  _hist[_histHead] = _rh;                      // every minute, for plateau detection
  _histHead = (_histHead + 1) % 60;
  if (_histCount < 60) _histCount++;
  // Only idle minutes describe the room's "normal" humidity
  if (_state != ST_IDLE) return;
  _win[_winHead] = _rh;
  _winHead = (_winHead + 1) % 60;
  if (_winCount < 60) _winCount++;
  _baseline = baselineFromWindow();
}

float Controller::baselineFromWindow() const {
  uint8_t n = min<uint8_t>(_winCount, settings.baselineWindowMin);
  if (n == 0) return _rh;
  float m = 100;
  for (uint8_t i = 0; i < n; i++) {
    uint8_t idx = (_winHead + 60 - 1 - i) % 60;
    if (_win[idx] < m) m = _win[idx];
  }
  return m;
}

// RH has fallen less than plateauDrop points over the last plateauMin minutes of this run
bool Controller::plateauReached(uint32_t runMs) const {
  if (settings.plateauDrop <= 0) return false;
  uint16_t m = settings.plateauMin;
  if (runMs < (uint32_t)m * 60000UL || _histCount <= m) return false;
  float then = _hist[(_histHead + 60 - 1 - m) % 60];
  return (then - _rh) < settings.plateauDrop;
}

// Accept current conditions as the room's normal level (after max-run or plateau)
void Controller::rebaseline() {
  for (uint8_t i = 0; i < 60; i++) _win[i] = _rh;
  _winCount = 60;
  _baseline = _rh;
}

// ---- helpers ---------------------------------------------------------------
uint32_t Controller::runSeconds() const {
  return (_state == ST_RUNNING || _state == ST_OVERRUN) ? (millis() - _runStart) / 1000 : 0;
}
uint32_t Controller::boostRemainingS() const {
  if (_mode != MODE_BOOST) return 0;
  int32_t r = (int32_t)(_boostUntil - millis());
  return r > 0 ? r / 1000 : 0;
}
uint32_t Controller::cooldownRemainingS() const {
  if (_state != ST_COOLDOWN) return 0;
  uint32_t total = (uint32_t)settings.cooldownMin * 60000UL, el = millis() - _cooldownStart;
  return el < total ? (total - el) / 1000 : 0;
}

void Controller::applyDuty(uint8_t pct) {
  // Ramp limit: max 5 % per update (2 s) to avoid audible jumps, except on/off
  if (pct != 0 && _target != 0) {
    if (pct > _target + 5) pct = _target + 5;
    else if (pct + 5 < _target) pct = _target - 5;
  }
  _target = pct;
  _fan->setDuty(pct, settings.kickStart);
}

void Controller::startRun(char trigger, uint32_t now) {
  _state = ST_RUNNING;
  _plateau = false;
  _runStart = now;
  _peak = _rh;
  _peakAt = now;
  _clearAt = 0;
  _runBaseline = _baseline;
  _trigger = trigger;
  _runEpoch = epochNow();
}

void Controller::finishRun(char endReason, uint32_t now) {
  if (_state == ST_RUNNING || _state == ST_OVERRUN) {
    ShowerEvent e;
    e.start     = _runEpoch;
    e.durationS = (uint16_t)min<uint32_t>((now - _runStart) / 1000, 65535);
    e.baseline  = _runBaseline;
    e.peak      = _peak;
    uint32_t clr = _clearAt ? _clearAt : now;
    e.clearS    = (uint16_t)min<uint32_t>((clr - _peakAt) / 1000, 65535);
    e.trigger   = _trigger;
    e.end       = endReason;
    _events->add(e);
  }
}

void Controller::setMode(Mode m) {
  uint32_t now = millis();
  if (m != MODE_AUTO && (_state == ST_RUNNING || _state == ST_OVERRUN)) finishRun('u', now);
  _mode = m;
  if (m == MODE_BOOST) _boostUntil = now + (uint32_t)settings.boostMin * 60000UL;
  if (m == MODE_AUTO) _state = ST_IDLE;
  else _state = ST_MANUAL;
}

// ---- main state machine ----------------------------------------------------
void Controller::update(float rh, float tempC, bool valid) {
  uint32_t now = millis();

  // Fan health (only once the tach has ever reported, so an unwired tach never alarms)
  _fanFault = _fan->tachSeen() && settings.minRpmAlarm > 0 && _fan->powered() &&
              _fan->poweredForMs() > FAN_FAULT_GRACE_MS && _fan->rpm() < settings.minRpmAlarm;

  if (valid) {
    _rh = rh;
    _t = tempC;
    if (isnan(_baseline)) {
      // No saved baseline (cold start). Never assume a humid reading is "normal":
      // if we boot mid-shower, cap the starting baseline below the trigger levels.
      float b = rh;
      float cap = settings.absOn - settings.riseOn;
      if (b > cap) b = cap;
      seedBaseline(b);
    }
  }

  // Manual modes run regardless of the sensor
  if (_mode == MODE_BOOST && (int32_t)(_boostUntil - now) <= 0) { _mode = MODE_AUTO; _state = ST_IDLE; }
  if (_mode == MODE_ON)    { _state = ST_MANUAL; applyDuty(settings.manualDuty); return; }
  if (_mode == MODE_OFF)   { _state = ST_MANUAL; applyDuty(0); return; }
  if (_mode == MODE_BOOST) { _state = ST_MANUAL; applyDuty(settings.boostDuty); return; }

  // AUTO with a dead sensor: finish any run and stay off
  if (!valid) {
    if (_state == ST_RUNNING || _state == ST_OVERRUN) finishRun('s', now);
    _state = ST_FAULT;
    applyDuty(0);
    return;
  }
  if (_state == ST_FAULT || _state == ST_MANUAL) _state = ST_IDLE;

  const float ex = _rh - _baseline;
  const bool triggerRise = ex >= settings.riseOn;
  const bool triggerAbs  = _rh >= settings.absOn;
  const bool isClear     = ex <= settings.riseOff && _rh < settings.absOn - settings.absHyst;
  const uint32_t runMs   = now - _runStart;

  switch (_state) {
    case ST_IDLE:
      if (triggerRise || triggerAbs) startRun(triggerRise ? 'r' : 'a', now);
      break;

    case ST_COOLDOWN:
      // Max runtime was hit: ignore triggers for a while, the room is just humid
      if (now - _cooldownStart >= (uint32_t)settings.cooldownMin * 60000UL) _state = ST_IDLE;
      break;

    case ST_RUNNING:
    case ST_OVERRUN:
      if (_rh > _peak) { _peak = _rh; _peakAt = now; }
      if (runMs >= (uint32_t)settings.maxRunMin * 60000UL) {
        finishRun('m', now);
        rebaseline();                 // so it doesn't instantly retrigger
        _state = ST_COOLDOWN;
        _cooldownStart = now;
        break;
      }
      if (_state == ST_RUNNING) {
        bool minDone = runMs >= (uint32_t)settings.minRunMin * 60000UL;
        bool stalled = minDone && !triggerRise && !triggerAbs && plateauReached(runMs);
        if ((isClear && minDone) || stalled) {
          _state = ST_OVERRUN;
          _overrunStart = now;
          _clearAt = now;
          _plateau = stalled && !isClear;
        }
      } else {  // OVERRUN
        if (triggerRise || triggerAbs) { _state = ST_RUNNING; _clearAt = 0; _plateau = false; }   // someone showers again
        else if (now - _overrunStart >= (uint32_t)settings.overrunMin * 60000UL) {
          finishRun(_plateau ? 'p' : 'n', now);
          if (_plateau) rebaseline();   // the fan can't get lower: treat this as the new normal
          _plateau = false;
          _state = ST_IDLE;
        }
      }
      break;

    default:
      _state = ST_IDLE;
  }

  // Duty for the resulting state
  uint8_t duty = 0;
  if (_state == ST_RUNNING) {
    float span = settings.riseFull - settings.riseOn;
    float f = span > 0 ? (ex - settings.riseOn) / span : 1.0f;
    if (f < 0) f = 0;
    if (f > 1) f = 1;
    if (triggerAbs && f < 0.5f) f = 0.5f;
    duty = settings.minDuty + (uint8_t)roundf(f * (settings.maxDuty - settings.minDuty));
    if (duty < settings.minDuty) duty = settings.minDuty;
  } else if (_state == ST_OVERRUN) {
    duty = settings.overrunDuty;
  }
  applyDuty(duty);
}
