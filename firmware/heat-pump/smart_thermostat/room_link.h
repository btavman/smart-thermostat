// room_link.h — receives the room sensor's readings by ESP-NOW, and pairs a new sensor.
// Start it after wifi_link::begin(): ESP-NOW needs the radio on.
#pragma once
#include "room_info.h"

namespace room_link {
void begin();
void tick(uint32_t now);
void startPairing(uint32_t now);
void stopPairing();
RoomInfo info(uint32_t now);
}
