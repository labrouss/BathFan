#pragma once
#include <Arduino.h>

// Minimal driver for Sensirion SHT3x (SHT30/31/35) and SHT4x (SHT40/41/45).
// Auto-detects the family on 0x44 / 0x45.
class ShtSensor {
public:
  enum Type : uint8_t { NONE = 0, SHT3X, SHT4X };

  bool        begin();
  bool        read(float& tempC, float& rh);
  Type        type() const { return _type; }
  const char* typeName() const;
  uint8_t     address() const { return _addr; }

private:
  uint8_t _addr = 0x44;
  Type    _type = NONE;

  bool probe(uint8_t addr);
  bool write16(uint16_t cmd);
  bool write8(uint8_t cmd);
  bool readWords(uint16_t* out, uint8_t words);
  static uint8_t crc8(const uint8_t* data, uint8_t len);
};
