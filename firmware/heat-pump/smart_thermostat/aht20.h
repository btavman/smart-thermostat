// aht20.h — small AHT20 driver that never blocks: start a measurement, collect it 100 ms later.
#pragma once
#include <Arduino.h>
#include <Wire.h>
#include "config.h"

class Aht20 {
public:
  bool  everFound = false;
  bool  valid = false;                 // a good reading arrived within SENSOR_TIMEOUT_MS
  float tempC = NAN, humidity = NAN;

  void begin() { configure(); nextAt = millis(); }

  void tick() {
    uint32_t now = millis();
    if (valid && now - goodAt >= SENSOR_TIMEOUT_MS) valid = false;
    if ((int32_t)(now - nextAt) < 0) return;
    if (!measuring) {
      const uint8_t cmd[] = {0xAC, 0x33, 0x00};
      if (send(cmd, 3)) { measuring = true; nextAt = now + 100; }
      else              { configure(); nextAt = now + 2000; }
      return;
    }
    measuring = false;
    nextAt = now + 2000;
    uint8_t d[7];
    if (Wire.requestFrom(ADDR, 7) != 7) return;
    for (uint8_t &b : d) b = Wire.read();
    if ((d[0] & 0x80) || crc8(d, 6) != d[6]) return;        // still busy, or corrupted on the cable
    if (!(d[0] & 0x08)) { configure(); return; }            // lost its calibration flag
    uint32_t h = ((uint32_t)d[1] << 12) | ((uint32_t)d[2] << 4) | (d[3] >> 4);
    uint32_t t = ((uint32_t)(d[3] & 0x0F) << 16) | ((uint32_t)d[4] << 8) | d[5];
    float tc = t * 200.0f / 1048576.0f - 50.0f, rh = h * 100.0f / 1048576.0f;
    const bool first = !valid;
    tempC    = first ? tc : tempC + 0.3f * (tc - tempC);    // light smoothing
    humidity = first ? rh : humidity + 0.3f * (rh - humidity);
    goodAt = now;
    everFound = valid = true;
  }

private:
  static constexpr uint8_t ADDR = 0x38;
  bool measuring = false;
  uint32_t nextAt = 0, goodAt = 0;

  static bool send(const uint8_t *p, size_t n) {
    Wire.beginTransmission(ADDR);
    Wire.write(p, n);
    return Wire.endTransmission() == 0;
  }
  static void configure() { const uint8_t c[] = {0xBE, 0x08, 0x00}; send(c, 3); }
  static uint8_t crc8(const uint8_t *p, int n) {
    uint8_t c = 0xFF;
    while (n--) { c ^= *p++; for (int i = 0; i < 8; i++) c = (c & 0x80) ? (c << 1) ^ 0x31 : c << 1; }
    return c;
  }
};
