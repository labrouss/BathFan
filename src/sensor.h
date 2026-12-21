#pragma once
#include <Arduino.h>

// Humidity/temperature sensor with auto-detection:
//   1. Sensirion SHT3x / SHT4x on I2C (SDA = D2, SCL = D1, address 0x44 / 0x45)
//   2. Aosong DHT11 / DHT22 (AM2302) single-wire on D2 (module OUT pin)
class HumSensor {
public:
  enum Type : uint8_t { NONE = 0, SHT3X, SHT4X, DHT11, DHT22 };

  bool        begin();                       // detect; safe to call again to re-probe
  bool        read(float& tempC, float& rh);
  Type        type() const { return _type; }
  const char* typeName() const;
  uint8_t     address() const { return _addr; }   // I2C address (SHT only)
  const char* diag() const { return _diag; }       // why the last detection/read failed

private:
  uint8_t  _addr = 0x44;
  Type     _type = NONE;
  uint32_t _lastDht = 0;
  char     _diag[112] = "not probed yet";

  // SHT (I2C)
  bool probeSht(uint8_t addr);
  bool readSht(float& tempC, float& rh);
  bool write16(uint16_t cmd);
  bool write8(uint8_t cmd);
  bool readWords(uint16_t* out, uint8_t words);
  static uint8_t crc8(const uint8_t* data, uint8_t len);

  // DHT (single wire)
  bool dhtRaw(uint8_t d[5]);
  bool readDht(float& tempC, float& rh);
};
