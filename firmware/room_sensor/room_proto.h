// room_proto.h — the ESP-NOW messages between the room sensor and the thermostat.
// The same file is in both sketch folders (smart_thermostat and room_sensor): keep the two copies identical.
//
// Pairing:  sensor  -> everyone    PairAsk   (repeated on channels 1-13)
//           thermostat -> sensor   PairOk    (a new random key)
// Readings: sensor  -> thermostat  Reading   (every 2 minutes, signed with the key)
//
// The signature stops other devices from faking a temperature. The key is sent once, during pairing.
#pragma once
#include <stdint.h>
#include <string.h>
#include "mbedtls/md.h"

namespace room {

constexpr uint32_t MAGIC = 0x314D5254;          // "TRM1"
constexpr uint8_t VERSION = 1;
constexpr int16_t NO_READING = INT16_MIN;       // the sensor chip did not answer
constexpr int KEY_LEN = 16, TAG_LEN = 8;

enum Kind : uint8_t { PAIR_ASK = 1, PAIR_OK = 2, READING = 3 };

struct __attribute__((packed)) PairAsk {
  uint32_t magic = MAGIC;
  uint8_t kind = PAIR_ASK, version = VERSION;
};

struct __attribute__((packed)) PairOk {
  uint32_t magic = MAGIC;
  uint8_t kind = PAIR_OK, version = VERSION;
  uint8_t key[KEY_LEN];
};

struct __attribute__((packed)) Reading {
  uint32_t magic = MAGIC;
  uint8_t kind = READING, version = VERSION;
  uint32_t seq;                                 // always grows, so an old message can't be played back
  int16_t centiC;                               // temperature x 100, or NO_READING
  uint16_t battMv;                              // 0 = not measured
  uint8_t tag[TAG_LEN];                         // signature of everything above
};

// HMAC-SHA256 of the message (without its tag), cut to 8 bytes
inline void sign(const uint8_t key[KEY_LEN], const Reading &r, uint8_t out[TAG_LEN]) {
  uint8_t full[32];
  mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), key, KEY_LEN,
                  (const uint8_t *)&r, sizeof(Reading) - TAG_LEN, full);
  memcpy(out, full, TAG_LEN);
}

inline bool signedBy(const uint8_t key[KEY_LEN], const Reading &r) {
  uint8_t t[TAG_LEN], diff = 0;
  sign(key, r, t);
  for (int i = 0; i < TAG_LEN; i++) diff |= t[i] ^ r.tag[i];
  return diff == 0;
}

}  // namespace room
