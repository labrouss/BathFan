#include "fan.h"
#include "config.h"

static volatile uint32_t s_tachPulses = 0;
static volatile uint32_t s_lastPulseUs = 0;

IRAM_ATTR static void tachIsr() {
  uint32_t now = micros();
  if (now - s_lastPulseUs < 500) return;   // debounce: >500 µs between edges (<60k RPM)
  s_lastPulseUs = now;
  s_tachPulses++;
}

void Fan::begin() {
  pinMode(PIN_FAN_POWER, OUTPUT);
  digitalWrite(PIN_FAN_POWER, LOW);        // fan unpowered at boot
  pinMode(PIN_FAN_PWM, OUTPUT);
  analogWriteRange(FAN_PWM_RANGE);
  analogWriteFreq(FAN_PWM_FREQ);
  writePwm(0);
  pinMode(PIN_FAN_TACH, INPUT_PULLUP);     // external 10k to 3V3 recommended as well
  attachInterrupt(digitalPinToInterrupt(PIN_FAN_TACH), tachIsr, FALLING);
  _lastRpmCalc = millis();
}

void Fan::writePwm(uint8_t pct) {
  if (pct > 100) pct = 100;
  uint32_t raw = (uint32_t)pct * FAN_PWM_RANGE / 100;
#if FAN_PWM_INVERT
  raw = FAN_PWM_RANGE - raw;
#endif
  if (raw == 0)                 { analogWrite(PIN_FAN_PWM, 0); digitalWrite(PIN_FAN_PWM, LOW); }
  else if (raw >= FAN_PWM_RANGE){ analogWrite(PIN_FAN_PWM, 0); digitalWrite(PIN_FAN_PWM, HIGH); }
  else                            analogWrite(PIN_FAN_PWM, raw);
}

void Fan::setDuty(uint8_t pct, bool kickStart) {
  if (pct > 100) pct = 100;
  if (pct == 0) {
    if (_powered) _runtimeMs += millis() - _runtimeMark;
    _powered = false;
    _kicking = false;
    _duty = 0;
    // Signal low while unpowered so the PWM pin never back-feeds the fan electronics
#if FAN_PWM_INVERT
    writePwm(100);
#else
    writePwm(0);
#endif
    digitalWrite(PIN_FAN_POWER, LOW);
    digitalWrite(PIN_LED, HIGH);
    return;
  }
  _duty = pct;
  if (!_powered) {
    _powered = true;
    _powerOnAt = millis();
    _runtimeMark = _powerOnAt;
    _kicking = kickStart;
    writePwm(_kicking ? 100 : pct);
    digitalWrite(PIN_FAN_POWER, HIGH);
    digitalWrite(PIN_LED, LOW);
  } else if (!_kicking) {
    writePwm(pct);
  }
}

void Fan::loop() {
  uint32_t now = millis();
  if (_kicking && now - _powerOnAt >= KICKSTART_MS) {
    _kicking = false;
    writePwm(_duty);
  }
  if (now - _lastRpmCalc >= 1000) {
    noInterrupts();
    uint32_t p = s_tachPulses;
    s_tachPulses = 0;
    interrupts();
    uint32_t dt = now - _lastRpmCalc;
    _lastRpmCalc = now;
    uint32_t r = p * 60000UL / (dt * TACH_PULSES_PER_REV);
    _rpm = r > 65535 ? 65535 : (uint16_t)r;
    if (!_powered) _rpm = 0;               // ignore noise / spin-down while off
    if (_rpm > 0) _tachSeen = true;
  }
}

uint32_t Fan::runtimeSeconds() const {
  uint32_t ms = _runtimeMs;
  if (_powered) ms += millis() - _runtimeMark;
  return ms / 1000;
}
