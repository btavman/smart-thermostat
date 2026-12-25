// room_info.h — what the screen, the phone page and the control logic know about the room sensor.
// Plain C++ so it can be tested on a PC.
#pragma once
#include <stdint.h>
#include "config.h"
#include "control.h"

struct RoomInfo {
  bool     paired = false;
  bool     pairing = false;      // the thermostat is waiting for a sensor to pair
  uint16_t pairLeftS = 0;
  bool     heard = false;        // at least one reading since power-up or pairing
  bool     fault = false;        // the sensor's chip did not answer
  float    tempC = 0;
  uint32_t ageS = 0;             // seconds since the last reading
  int      rssi = 0;
  uint16_t battMv = 0;           // 0 = not measured

  // Recent enough to control the heating and cooling
  bool fresh() const { return paired && heard && !fault && ageS < ROOM_TIMEOUT_MS / 1000 && plausibleTemp(tempC); }
};
