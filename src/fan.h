#pragma once
#include <Arduino.h>

// 4-pin fan driver: high-side power switch + 25 kHz PWM + tach RPM.
class Fan {
public:
  void     begin();
  void     loop();                    // call often: RPM calc, kick-start timing
  void     setDuty(uint8_t pct, bool kickStart);   // 0 = power off
  uint8_t  duty() const { return _duty; }
  bool     powered() const { return _powered; }
  uint16_t rpm() const { return _rpm; }
  bool     tachSeen() const { return _tachSeen; }  // any pulse since boot
  uint32_t poweredForMs() const { return _powered ? millis() - _powerOnAt : 0; }
  uint32_t runtimeSeconds() const;    // cumulative since boot

private:
  void     writePwm(uint8_t pct);
  uint8_t  _duty = 0;
  bool     _powered = false;
  bool     _kicking = false;
  uint32_t _powerOnAt = 0;
  uint16_t _rpm = 0;
  bool     _tachSeen = false;
  uint32_t _lastRpmCalc = 0;
  uint32_t _runtimeMs = 0;
  uint32_t _runtimeMark = 0;
};
