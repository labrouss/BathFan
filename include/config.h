#pragma once
// ============================================================================
//  BathFan — build-time configuration
//  Runtime settings (thresholds, timers, duties) live in the web UI.
// ============================================================================

#define FW_NAME "BathFan"
#ifndef FW_VERSION
#define FW_VERSION "26.12.21.5"
#endif

// ---- Pins (NodeMCU v1.0 / Wemos D1 mini labels — identical mapping) ---------------------------------
#define PIN_SDA        D2   // GPIO4  - sensor SDA
#define PIN_SCL        D1   // GPIO5  - sensor SCL
#define PIN_FAN_PWM    D5   // GPIO14 - fan PWM (blue on standard 4-pin fans)
#define PIN_FAN_TACH   D6   // GPIO12 - fan tach (green), 10k pull-up to 3V3
#define PIN_FAN_POWER  D7   // GPIO13 - high-side switch driver (HIGH = fan powered)
#define PIN_LED        D4   // GPIO2  - on-board LED (active LOW), lit while fan runs

// ---- Fan -------------------------------------------------------------------
#define FAN_PWM_FREQ        25000   // Intel 4-wire spec: 21–28 kHz
#define FAN_PWM_RANGE       1000
// 1 = PWM line driven through an inverting open-drain transistor (2N7000 / BSS138).
// Default for Delta server fans, whose PWM input is pulled up to 5 V internally.
// Set to 0 only if the fan's PWM pull-up measures <= 3.6 V and you wire D5 directly.
#ifndef FAN_PWM_INVERT
#define FAN_PWM_INVERT      1
#endif
#define TACH_PULSES_PER_REV 2       // standard for PC/server fans
#define KICKSTART_MS        1500    // full-speed spin-up when kick-start enabled
#define FAN_FAULT_GRACE_MS  15000   // spin-up time before RPM is checked

// ---- Sensor ----------------------------------------------------------------
#define SENSOR_INTERVAL_MS  2000
#define SENSOR_EMA_ALPHA    0.35f   // smoothing of RH / temperature readings
#define SENSOR_FAIL_LIMIT   5       // consecutive failures before "sensor fault"

// ---- Logging ---------------------------------------------------------------
#define HISTORY_INTERVAL_S  60      // one sample per minute
#define HISTORY_LEN         1440    // 24 h in RAM (8 bytes/sample ≈ 11.5 KB)
#define EVENTS_MAX          50      // shower events kept in flash

// ---- Network ---------------------------------------------------------------
#define HOSTNAME_DEFAULT    "bathfan"
#define AP_NAME             "BathFan-Setup"
#define PORTAL_TIMEOUT_S    300
#define NTP_SERVER_1        "pool.ntp.org"
#define NTP_SERVER_2        "time.google.com"
#define TZ_INFO             "EET-2EEST,M3.5.0/3,M10.5.0/4"   // Europe/Athens
