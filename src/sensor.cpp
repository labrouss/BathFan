#include "sensor.h"
#include "config.h"
#include <Wire.h>

uint8_t HumSensor::crc8(const uint8_t* data, uint8_t len) {
  uint8_t crc = 0xFF;
  for (uint8_t i = 0; i < len; i++) {
    crc ^= data[i];
    for (uint8_t b = 0; b < 8; b++) crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x31) : (uint8_t)(crc << 1);
  }
  return crc;
}

bool HumSensor::write16(uint16_t cmd) {
  Wire.beginTransmission(_addr);
  Wire.write((uint8_t)(cmd >> 8));
  Wire.write((uint8_t)(cmd & 0xFF));
  return Wire.endTransmission() == 0;
}

bool HumSensor::write8(uint8_t cmd) {
  Wire.beginTransmission(_addr);
  Wire.write(cmd);
  return Wire.endTransmission() == 0;
}

bool HumSensor::readWords(uint16_t* out, uint8_t words) {
  uint8_t n = words * 3;
  if (Wire.requestFrom(_addr, n) != n) return false;
  for (uint8_t i = 0; i < words; i++) {
    uint8_t b[3] = {(uint8_t)Wire.read(), (uint8_t)Wire.read(), (uint8_t)Wire.read()};
    if (crc8(b, 2) != b[2]) return false;
    out[i] = ((uint16_t)b[0] << 8) | b[1];
  }
  return true;
}

bool HumSensor::probeSht(uint8_t addr) {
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

bool HumSensor::begin() {
  // A DHT that already works keeps D2 as a plain GPIO: don't start I2C on it again
  if (_type == DHT11 || _type == DHT22) {
    float t, h;
    if (readDht(t, h)) return true;
  }
  _type = NONE;

  // 1) SHT3x / SHT4x on I2C
  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setClock(100000);
  if (probeSht(0x44) || probeSht(0x45)) { snprintf(_diag, sizeof(_diag), "SHT at 0x%02X", _addr); return true; }
  _addr = 0x44;

  // 2) DHT11 / DHT22 on the SDA pin (D2)
  pinMode(PIN_SDA, INPUT_PULLUP);
  if (millis() < 1500) delay(1500 - millis());     // DHT needs ~1 s after power-up
  uint8_t d[5];
  for (uint8_t attempt = 0; attempt < 3; attempt++) {
    if (attempt) delay(1100);
    if (dhtRaw(d)) {
      // DHT22 sends RH x10 as 16 bits -> high byte <= 3 (<= 100.0 %).
      // DHT11 sends integer RH in byte 0 (20..95 %), so byte 0 > 3.
      _type = (d[0] > 3) ? DHT11 : DHT22;
      return true;
    }
    Serial.printf("[sensor] no SHT on I2C; %s\n", _diag);
  }
  return false;
}

bool HumSensor::read(float& tempC, float& rh) {
  switch (_type) {
    case SHT3X: case SHT4X: return readSht(tempC, rh);
    case DHT11: case DHT22: return readDht(tempC, rh);
    default: return false;
  }
}

bool HumSensor::readSht(float& tempC, float& rh) {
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

const char* HumSensor::typeName() const {
  switch (_type) {
    case SHT3X: return "SHT3x";
    case SHT4X: return "SHT4x";
    case DHT11: return "DHT11";
    case DHT22: return "DHT22";
    default:    return "none";
  }
}

// ---------------------------------------------------------------------------
// DHT11 / DHT22 single-wire protocol
//   host: pull low >= 18 ms, release -> sensor: 80 us low, 80 us high, then
//   40 bits, each = 50 us low + 26-28 us high (0) or 70 us high (1)
// ---------------------------------------------------------------------------
static inline uint32_t dhtWait(uint8_t pin, int level, uint32_t timeoutUs) {
  uint32_t start = micros();
  while (digitalRead(pin) == level) {
    if (micros() - start > timeoutUs) return UINT32_MAX;
  }
  return micros() - start;
}

bool HumSensor::dhtRaw(uint8_t d[5]) {
  const uint8_t pin = PIN_SDA;
  uint32_t dur[80];

  pinMode(pin, INPUT_PULLUP);
  delayMicroseconds(50);
  if (digitalRead(pin) == LOW) {
    snprintf(_diag, sizeof(_diag), "DHT: D2 is held LOW while idle (OUT/GND swapped? short?)");
    return false;
  }

  pinMode(pin, OUTPUT);
  digitalWrite(pin, LOW);
  delay(20);                                    // start signal (DHT11 needs >= 18 ms)

  int stage = 0, bit = -1;
  noInterrupts();                               // ~5 ms of tight timing
  pinMode(pin, INPUT_PULLUP);
  if (dhtWait(pin, HIGH, 250) == UINT32_MAX) stage = 1;          // sensor never pulled low
  else if (dhtWait(pin, LOW, 200) == UINT32_MAX) stage = 2;      // ~80 us response low
  else if (dhtWait(pin, HIGH, 200) == UINT32_MAX) stage = 3;     // ~80 us response high
  else {
    for (uint8_t i = 0; i < 80; i += 2) {
      dur[i]     = dhtWait(pin, LOW, 200);
      dur[i + 1] = dhtWait(pin, HIGH, 200);
      if (dur[i] == UINT32_MAX || dur[i + 1] == UINT32_MAX) { stage = 4; bit = i / 2; break; }
    }
  }
  interrupts();

  switch (stage) {
    case 1: snprintf(_diag, sizeof(_diag), "DHT: no response on D2 (wiring: VCC->3V3, OUT->D2, GND->GND?)"); return false;
    case 2: snprintf(_diag, sizeof(_diag), "DHT: response low phase timed out"); return false;
    case 3: snprintf(_diag, sizeof(_diag), "DHT: response high phase timed out"); return false;
    case 4: snprintf(_diag, sizeof(_diag), "DHT: data timed out at bit %d of 40", bit); return false;
  }

  memset(d, 0, 5);
  for (uint8_t i = 0; i < 40; i++) {
    d[i / 8] <<= 1;
    if (dur[2 * i + 1] > dur[2 * i]) d[i / 8] |= 1;   // high longer than low -> 1
  }
  if (d[4] != (uint8_t)(d[0] + d[1] + d[2] + d[3])) {
    snprintf(_diag, sizeof(_diag), "DHT: checksum error %02X %02X %02X %02X %02X", d[0], d[1], d[2], d[3], d[4]);
    return false;
  }
  snprintf(_diag, sizeof(_diag), "DHT: ok %02X %02X %02X %02X %02X", d[0], d[1], d[2], d[3], d[4]);
  return true;
}

bool HumSensor::readDht(float& tempC, float& rh) {
  uint8_t d[5];
  if (!dhtRaw(d)) return false;
  if (_type == DHT11) {
    rh    = d[0] + d[1] * 0.1f;
    tempC = d[2] + (d[3] & 0x7F) * 0.1f;
    if (d[3] & 0x80) tempC = -tempC;
  } else {
    rh    = (((uint16_t)d[0] << 8) | d[1]) * 0.1f;
    tempC = ((((uint16_t)d[2] & 0x7F) << 8) | d[3]) * 0.1f;
    if (d[2] & 0x80) tempC = -tempC;
  }
  if (rh < 0 || rh > 100 || tempC < -40 || tempC > 80) return false;
  return true;
}
