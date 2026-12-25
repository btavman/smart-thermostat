// room_sensor.ino — room temperature sensor for the smart thermostat
//
// Board:   "Nologo ESP32C3 Super Mini", ESP32 core 3.x, USB CDC On Boot: Enabled
// Library: none to install (the TMP1075 sensor driver is in this folder)
// Wiring:  TMP1075 V+ -> 3V3, GND -> GND, SDA -> GPIO6, SCL -> GPIO7  (ALERT not used)
//
// What it does: wakes up every 2 minutes, reads the temperature once, sends it to the
// thermostat by ESP-NOW and goes back to deep sleep. It knows nothing about your settings:
// the thermostat decides everything.
//
// Pairing: on the thermostat open Settings > Room sensor > Pair. Then on this board press
// RESET, and press BOOT while the blue light blinks slowly (5 seconds). A sensor that has
// never been paired starts pairing by itself after RESET.
// (BOOT alone can't wake the chip from deep sleep, which is why RESET comes first.)
//
// Uploading: the board sleeps most of the time, so hold BOOT, tap RESET, release BOOT, then upload.

#include <Preferences.h>
#include <WiFi.h>
#include <Wire.h>
#include "esp_now.h"
#include "esp_sleep.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "nvs_flash.h"
#include "TMP1075.h"
#include "room_proto.h"

// ---- Options -------------------------------------------------------------------
constexpr uint32_t REPORT_S = 120;     // one reading every 2 minutes
#define STAY_AWAKE 0                   // 1 = no deep sleep, so the Serial Monitor stays connected (testing only)
#define BLINK_ON_SEND 1                // 1 = a short blink after each reading the thermostat received (turn off for batteries)

// Clean start: when this number differs from the one stored on the board, the saved pairing is erased once.
// After that, power cuts erase nothing. Add 1 and upload to erase it again.
constexpr uint8_t CLEAN_START_ID = 1;

// ---- Pins ----------------------------------------------------------------------
constexpr int SDA_PIN = 6, SCL_PIN = 7;
constexpr int LED_PIN = 8, LED_ON = LOW, LED_OFF = HIGH;    // on-board blue LED, active-low
constexpr int BUTTON_PIN = 9;                                 // on-board BOOT button, LOW when pressed

constexpr uint8_t BROADCAST[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
constexpr uint32_t PAIR_WINDOW_MS = 5000, PAIR_SEARCH_MS = 60000, PAIR_LISTEN_MS = 300;

// ---- Kept in RTC memory: survives deep sleep, lost when the power is cut ---------
RTC_DATA_ATTR uint32_t counter = 0;
RTC_DATA_ATTR uint8_t channel = 0;

// ---- Kept in flash -----------------------------------------------------------------
struct Link {
  bool paired = false;
  uint8_t mac[6] = {}, key[room::KEY_LEN] = {}, channel = 1;
  uint16_t epoch = 0;                                       // +1 at every power-up, so message numbers keep growing
} saved;

TMP1075 tmp(0x48);                                          // A0 = A1 = A2 = GND
volatile int sendResult = -1;                               // -1 waiting, 0 received, 1 not received
volatile bool pairArrived = false;
room::PairOk pairMsg;
uint8_t pairFrom[6];
volatile uint32_t otherPackets = 0;                         // received, but not a pairing answer (for the log)

void onSent(const esp_now_send_info_t *, esp_now_send_status_t s) { sendResult = s == ESP_NOW_SEND_SUCCESS ? 0 : 1; }

void onReceive(const esp_now_recv_info_t *info, const uint8_t *data, int len) {
  if (pairArrived) return;
  room::PairOk m;
  if (len != (int)sizeof m) { otherPackets = otherPackets + 1; return; }
  memcpy(&m, data, len);
  if (m.magic != room::MAGIC || m.kind != room::PAIR_OK || m.version != room::VERSION) { otherPackets = otherPackets + 1; return; }
  pairMsg = m;
  memcpy(pairFrom, info->src_addr, 6);
  pairArrived = true;
}

void led(bool on) { digitalWrite(LED_PIN, on ? LED_ON : LED_OFF); }

// ---------------------------------------------------------------- flash

void loadLink() {
  Preferences p;
  p.begin("room", true);
  saved.paired = p.getBytes("mac", saved.mac, 6) == 6 && p.getBytes("key", saved.key, room::KEY_LEN) == room::KEY_LEN;
  saved.channel = p.getUChar("ch", 1);
  saved.epoch = p.getUShort("epoch", 0);
  p.end();
}

void saveLink() {
  Preferences p;
  p.begin("room", false);
  p.putBytes("mac", saved.mac, 6);
  p.putBytes("key", saved.key, room::KEY_LEN);
  p.putUChar("ch", saved.channel);
  p.putUShort("epoch", saved.epoch);
  p.end();
}

void cleanStartIfNeeded() {
  Preferences p;
  if (!p.begin("install", false)) return;
  const bool done = p.getUChar("clean", 0) == CLEAN_START_ID;
  p.end();
  if (done) return;
  nvs_flash_deinit();
  nvs_flash_erase();
  nvs_flash_init();
  p.begin("install", false);
  p.putUChar("clean", CLEAN_START_ID);
  p.end();
}

// If anything ever hangs, restart instead of staying silent
void restartIfStuck() {
#if !STAY_AWAKE
  esp_timer_create_args_t a = {};
  a.callback = [](void *) { esp_restart(); };
  a.name = "stuck";
  esp_timer_handle_t t;
  if (esp_timer_create(&a, &t) == ESP_OK) esp_timer_start_once(t, 120ULL * 1000000);   // pairing takes up to 80 s
#endif
}

// ---------------------------------------------------------------- radio

void radioOn() {
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();                                        // never join a Wi-Fi network saved by an older sketch
  WiFi.setTxPower(WIFI_POWER_8_5dBm);                       // many Super Mini antennas misbehave at full power
  const esp_err_t e = esp_now_init();
  if (e != ESP_OK) Serial.printf("ERROR: ESP-NOW did not start (%d)\n", e);
  esp_now_register_send_cb(onSent);
  esp_now_register_recv_cb(onReceive);
}

void useChannel(uint8_t ch) {
  const esp_err_t e = esp_wifi_set_channel(ch, WIFI_SECOND_CHAN_NONE);
  if (e != ESP_OK) Serial.printf("ERROR: could not switch to channel %u (%d)\n", ch, e);
}

void addPeer(const uint8_t *mac) {
  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, mac, 6);
  peer.channel = 0;                                         // whatever channel the radio is on
  peer.ifidx = WIFI_IF_STA;
  if (esp_now_is_peer_exist(mac)) esp_now_mod_peer(&peer); else esp_now_add_peer(&peer);
}

// True if the thermostat's radio confirmed it received the message
bool sendOnce(const void *msg, size_t len) {
  sendResult = -1;
  if (esp_now_send(saved.mac, (const uint8_t *)msg, len) != ESP_OK) return false;
  const uint32_t t0 = millis();
  while (sendResult < 0 && millis() - t0 < 50) delay(1);
  return sendResult == 0;
}

// ---------------------------------------------------------------- pairing

bool bootPressedInWindow() {
  Serial.println("Press BOOT now to pair (5 s)");
  const uint32_t t0 = millis();
  while (millis() - t0 < PAIR_WINDOW_MS) {
    led((millis() - t0) % 1000 < 500);                      // slow blink
    if (digitalRead(BUTTON_PIN) == LOW) { led(false); return true; }
    delay(10);
  }
  led(false);
  return false;
}

bool pair() {
  Serial.printf("Pairing: this sensor is %s. Looking for a thermostat in pairing mode...\n", WiFi.macAddress().c_str());
  addPeer(BROADCAST);
  const room::PairAsk ask;
  pairArrived = false;
  const uint32_t t0 = millis();
  for (int round = 1; millis() - t0 < PAIR_SEARCH_MS; round++) {
    int sendErrors = 0;
    for (uint8_t ch = 1; ch <= 13 && !pairArrived; ch++) {
      useChannel(ch);
      if (esp_now_send(BROADCAST, (const uint8_t *)&ask, sizeof ask) != ESP_OK) sendErrors++;
      const uint32_t t1 = millis();
      while (!pairArrived && millis() - t1 < PAIR_LISTEN_MS) { led(millis() % 200 < 100); delay(5); }   // fast blink
      if (pairArrived) {
        memcpy(saved.mac, pairFrom, 6);
        memcpy(saved.key, pairMsg.key, room::KEY_LEN);
        saved.channel = channel = ch;
        saved.paired = true;
        saveLink();
        Serial.printf("Paired with %02X:%02X:%02X:%02X:%02X:%02X on channel %u\n", saved.mac[0], saved.mac[1],
                      saved.mac[2], saved.mac[3], saved.mac[4], saved.mac[5], ch);
        led(true); delay(1500); led(false);                 // long light = paired
        return true;
      }
    }
    Serial.printf("  round %d: asked on channels 1-13, %d send errors, %lu other messages heard\n", round, sendErrors,
                  (unsigned long)otherPackets);
  }
  Serial.println("No thermostat answered");
  for (int i = 0; i < 3; i++) { led(true); delay(400); led(false); delay(400); }   // three blinks = failed
  return false;
}

// ---------------------------------------------------------------- one reading

void report() {
  const float c = tmp.begin(SDA_PIN, SCL_PIN, 100000) ? tmp.readOneShotC() : NAN;   // leaves the chip asleep

  if (counter > 0xFFFFF) { counter = 0; saved.epoch++; saveLink(); }                // after about 4 years
  room::Reading r;
  r.seq = (uint32_t)saved.epoch << 20 | counter++;
  r.centiC = isnan(c) ? room::NO_READING : (int16_t)lroundf(c * 100);
  r.battMv = 0;                                             // phase 2: battery voltage
  room::sign(saved.key, r, r.tag);

  addPeer(saved.mac);
  if (!channel) channel = saved.channel;
  useChannel(channel);
  bool ok = sendOnce(&r, sizeof r) || sendOnce(&r, sizeof r);
  if (!ok) {                                                // the router may have moved the thermostat to another channel
    for (uint8_t ch = 1; ch <= 13 && !ok; ch++) {
      if (ch == channel) continue;
      useChannel(ch);
      if ((ok = sendOnce(&r, sizeof r))) {
        channel = ch;
        if (saved.channel != ch) { saved.channel = ch; saveLink(); }
      }
    }
  }
  if (isnan(c)) Serial.printf("TMP1075 not found (error %d). ", tmp.lastError());
  else Serial.printf("%.2f C. ", c);
  Serial.printf(ok ? "Sent on channel %u\n" : "Thermostat did not answer\n", channel);
#if BLINK_ON_SEND
  if (ok) { led(true); delay(20); led(false); }
#endif
}

void sleepUntilNext(uint32_t awakeMs) {
  const uint32_t waitMs = REPORT_S * 1000 > awakeMs ? REPORT_S * 1000 - awakeMs : 1000;
#if STAY_AWAKE
  delay(waitMs);
#else
  Serial.flush();
  pinMode(LED_PIN, INPUT);                                  // LED stays dark while asleep
  esp_sleep_enable_timer_wakeup((uint64_t)waitMs * 1000);
  esp_deep_sleep_start();
#endif
}

void setup() {
  const uint32_t t0 = millis();
  pinMode(LED_PIN, OUTPUT);
  led(false);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  Serial.begin(115200);
  Serial.setTxTimeoutMs(0);                                 // never wait for a Serial Monitor that isn't there
  restartIfStuck();

  const bool coldStart = esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_TIMER;
  if (coldStart) cleanStartIfNeeded();
  loadLink();
  bool wantPair = false;
  if (coldStart) {                                          // power-up or RESET, not a wake-up from sleep
    while (!Serial && millis() - t0 < 2000) delay(10);      // give the Serial Monitor a moment to reconnect
    Serial.printf("\nRoom sensor. %s\n", saved.paired ? "Paired." : "Not paired yet: searching for the thermostat.");
    counter = 0;
    channel = saved.channel;
    saved.epoch++;
    if (saved.paired) saveLink();
    wantPair = !saved.paired || bootPressedInWindow();
  }
  radioOn();
  if (wantPair && !pair() && !saved.paired) {
    Serial.println("Press RESET to try pairing again");
    Serial.flush();
    pinMode(LED_PIN, INPUT);
    esp_deep_sleep_start();                                 // sleeps until RESET
  }
  report();
  sleepUntilNext(millis() - t0);
}

void loop() {                                               // only reached with STAY_AWAKE 1
  const uint32_t t0 = millis();
  report();
  sleepUntilNext(millis() - t0);
}
