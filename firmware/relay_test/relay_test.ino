// relay_test.ino — switches one relay at a time, so each can be matched to its terminal.
// KEEP CN1 EMPTY. Board: "ESP32 Dev Module". Serial Monitor: 115200 baud. The screen stays dark.
#include "pins.h"

struct Relay { uint8_t pin; const char *name; };
const Relay RELAYS[] = {
  {PIN_RLY_WOB,   "RLY1 (GPIO33) -> W/O/B"},
  {PIN_RLY_Y,     "RLY2 (GPIO25) -> Y"},
  {PIN_RLY_G,     "RLY3 (GPIO26) -> G"},
  {PIN_RLY_SPARE, "RLY4 (GPIO27) -> SPARE"},
};

void setup() {
  for (const Relay &r : RELAYS) { digitalWrite(r.pin, LOW); pinMode(r.pin, OUTPUT); digitalWrite(r.pin, LOW); }
  pinMode(PIN_TFT_BL, OUTPUT);
  digitalWrite(PIN_TFT_BL, LOW);
  Serial.begin(115200);
  delay(3000);
}

void loop() {
  Serial.println("\n--- New round: keep CN1 empty ---");
  for (const Relay &r : RELAYS) {
    Serial.printf("ON:  %s\n", r.name);
    digitalWrite(r.pin, HIGH);
    delay(5000);
    digitalWrite(r.pin, LOW);
    Serial.println("off");
    delay(2000);
  }
  delay(3000);
}
