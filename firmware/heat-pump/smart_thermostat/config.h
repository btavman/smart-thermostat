// config.h — build options and limits. For the wall: BENCH_MODE 0 and RELAYS_ENABLED 1.
#pragma once
#include <stdint.h>

#define FW_VERSION      "1.0"

// 1 = desk testing: 5-minute waits become 10 seconds and "BENCH" shows on the screen.
// MUST be 0 on the wall: the real waits protect the compressor.
#define BENCH_MODE      0

// 0 = relay pins stay LOW and the screen only shows what they would do. 1 = relays really switch.
#define RELAYS_ENABLED  1

// Clean start: when this number differs from the one stored on the board, everything saved (Wi-Fi, room sensor,
// settings) is erased once at the next start. Later power cuts erase nothing.
// The same thing without uploading: Settings > Factory reset.
#define CLEAN_START_ID  1

// 1 = the screen is mounted upside down, so turn the picture by 180 degrees.
#define SCREEN_FLIPPED  1

// Heat pump valve type: true = O-type (24 V on the O/B wire in COOLING), false = B-type (24 V in HEATING).
// Measure it on your old thermostat before installing (see the README). The wrong value swaps heating and cooling.
#define VALVE_ON_IN_COOL true

#if BENCH_MODE
constexpr uint32_t BOOT_DELAY_MS   = 10UL * 1000;
constexpr uint32_t MIN_OFF_MS      = 10UL * 1000;
constexpr uint32_t MIN_RUN_MS      = 10UL * 1000;
constexpr uint32_t VALVE_SETTLE_MS = 2UL * 1000;
#else
constexpr uint32_t BOOT_DELAY_MS   = 5UL * 60 * 1000;
constexpr uint32_t MIN_OFF_MS      = 5UL * 60 * 1000;
constexpr uint32_t MIN_RUN_MS      = 5UL * 60 * 1000;
constexpr uint32_t VALVE_SETTLE_MS = 5UL * 1000;
#endif

constexpr float SWING_C      = 0.5f;   // start this far from the target, stop at the target
constexpr float TARGET_MIN_C = 16.0f;
constexpr float TARGET_MAX_C = 30.0f;

// Safety cutoffs, whatever the target says and whichever sensor is in control
constexpr float HEAT_CUTOFF_C = 32.0f;   // heating stops at once if any sensor in use, or the thermostat's own, is this hot
constexpr float COOL_CUTOFF_C = 14.0f;   // cooling stops at once if one is this cold

constexpr uint32_t SENSOR_TIMEOUT_MS = 30UL * 1000;   // no good reading for this long = sensor failed

constexpr uint32_t ROOM_TIMEOUT_MS = 10UL * 60 * 1000;   // room sensor silent this long = use the thermostat's own sensor

// The build fails if the wall version ever gets unsafe numbers
static_assert(TARGET_MAX_C < HEAT_CUTOFF_C - 1 && TARGET_MIN_C > COOL_CUTOFF_C + 1, "cutoffs must be outside the target range");
#if !BENCH_MODE
static_assert(BOOT_DELAY_MS >= 300000 && MIN_OFF_MS >= 300000 && MIN_RUN_MS >= 180000 && VALVE_SETTLE_MS >= 2000,
              "compressor waits are too short for real equipment");
#endif
