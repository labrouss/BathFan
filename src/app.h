#pragma once
#include "sensor.h"
#include "fan.h"
#include "history.h"
#include "controller.h"

// Shared runtime state (defined in main.cpp)
struct App {
  HumSensor  sensor;
  Fan        fan;
  History    history;
  EventLog   events;
  Controller ctrl;
  float      rh = NAN, tempC = NAN;   // smoothed + calibrated
  bool       sensorOk = false;
  uint8_t    sensorFails = 0;
  uint32_t   sensorErrors = 0;        // total failed reads since boot
  bool       restartPending = false;
  uint32_t   restartAt = 0;
};
extern App app;

float dewPoint(float tC, float rh);
uint32_t epochNow();
