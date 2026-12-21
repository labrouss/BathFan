#include "sht.h"
#include <Wire.h>

uint8_t ShtSensor::crc8(const uint8_t* data, uint8_t len) {
  uint8_t crc = 0xFF;
  for (uint8_t i = 0; i < len; i++) {
    crc ^= data[i];
    for (uint8_t b = 0; b < 8; b++) crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x31) : (uint8_t)(crc << 1);
  }
  return crc;
}

bool ShtSensor::write16(uint16_t cmd) {
  Wire.beginTransmission(_addr);
  Wire.write((uint8_t)(cmd >> 8));
  Wire.write((uint8_t)(cmd & 0xFF));
  return Wire.endTransmission() == 0;
}

bool ShtSensor::write8(uint8_t cmd) {
  Wire.beginTransmission(_addr);
  Wire.write(cmd);
  return Wire.endTransmission() == 0;
}

bool ShtSensor::readWords(uint16_t* out, uint8_t words) {
  uint8_t n = words * 3;
  if (Wire.requestFrom(_addr, n) != n) return false;
  for (uint8_t i = 0; i < words; i++) {
    uint8_t b[3] = {(uint8_t)Wire.read(), (uint8_t)Wire.read(), (uint8_t)Wire.read()};
    if (crc8(b, 2) != b[2]) return false;
    out[i] = ((uint16_t)b[0] << 8) | b[1];
  }
  return true;
}

bool ShtSensor::probe(uint8_t addr) {
  _addr = addr;
  uint16_t w[2];

  // SHT3x: read status register (0xF32D) -> 1 word with CRC
  if (write16(0xF32D)) {
    delay(2);
    if (readWords(w, 1)) { _type = SHT3X; return true; }
  }
  // SHT4x: read serial number (0x89) -> 2 words with CRC
  if (write8(0x89)) {
    delay(2);
    if (readWords(w, 2)) { _type = SHT4X; return true; }
  }
  return false;
}

bool ShtSensor::begin() {
  _type = NONE;
  if (probe(0x44)) return true;
  if (probe(0x45)) return true;
  _addr = 0x44;
  return false;
}

bool ShtSensor::read(float& tempC, float& rh) {
  if (_type == NONE) return false;
  uint16_t w[2];
  if (_type == SHT3X) {
    if (!write16(0x2400)) return false;      // single shot, high repeatability, no stretching
    delay(16);
    if (!readWords(w, 2)) return false;
    tempC = -45.0f + 175.0f * w[0] / 65535.0f;
    rh    = 100.0f * w[1] / 65535.0f;
  } else {
    if (!write8(0xFD)) return false;         // high precision measurement
    delay(10);
    if (!readWords(w, 2)) return false;
    tempC = -45.0f + 175.0f * w[0] / 65535.0f;
    rh    = -6.0f + 125.0f * w[1] / 65535.0f;
  }
  if (rh < 0) rh = 0;
  if (rh > 100) rh = 100;
  return true;
}

const char* ShtSensor::typeName() const {
  switch (_type) {
    case SHT3X: return "SHT3x";
    case SHT4X: return "SHT4x";
    default:    return "none";
  }
}
