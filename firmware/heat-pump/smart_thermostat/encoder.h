// encoder.h — knob and push button, sampled by a 1 ms timer so nothing is missed while the screen draws.
#pragma once
#include <Arduino.h>
#include "esp_timer.h"
#include "pins.h"

namespace knob {
static volatile int32_t  detents = 0;
static volatile uint32_t presses = 0;

static inline uint8_t readAB() { return (digitalRead(PIN_ENC_A) << 1) | digitalRead(PIN_ENC_B); }

static uint8_t stableAB, candAB, sameAB;
static int8_t  subStep;
static uint8_t swCount;
static bool    swDown;

static void sample(void *) {
  // index = (previous AB << 2) | current AB
  static const int8_t QDEC[16] = {0, -1, 1, 0,  1, 0, 0, -1,  -1, 0, 0, 1,  0, 1, -1, 0};
  uint8_t raw = readAB();
  if (raw == candAB) { if (sameAB < 255) sameAB++; } else { candAB = raw; sameAB = 1; }
  if (sameAB == 2 && candAB != stableAB) {             // same for 2 ms: accept it
    subStep += QDEC[(stableAB << 2) | candAB];
    stableAB = candAB;
    if (stableAB == 0b00 || stableAB == 0b11) {        // resting position (one click)
      if (subStep >= 2) detents = detents + 1;
      else if (subStep <= -2) detents = detents - 1;
      subStep = 0;
    }
  }
  // Push button: LOW when pressed, 20 ms debounce both ways
  bool down = digitalRead(PIN_ENC_SW) == LOW;
  if (down == swDown) swCount = 0;
  else if (++swCount >= 20) { swDown = down; swCount = 0; if (down) presses = presses + 1; }
}

static void begin() {
  pinMode(PIN_ENC_A, INPUT);     // the 10 k pull-ups are on the mainboard
  pinMode(PIN_ENC_B, INPUT);
  pinMode(PIN_ENC_SW, INPUT);
  stableAB = candAB = readAB();
  sameAB = 2;
  swDown = digitalRead(PIN_ENC_SW) == LOW;             // held at power-up is not a press
  esp_timer_create_args_t a = {};
  a.callback = &sample;
  a.name = "knob";
  a.skip_unhandled_events = true;
  esp_timer_handle_t t;
  ESP_ERROR_CHECK(esp_timer_create(&a, &t));
  ESP_ERROR_CHECK(esp_timer_start_periodic(t, 1000));
}
}  // namespace knob
