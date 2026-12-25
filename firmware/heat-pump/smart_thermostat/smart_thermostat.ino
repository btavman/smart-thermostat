// smart_thermostat.ino — Smart Thermostat Rev 1 mainboard, single-stage heat pump
// NOT for a furnace, boiler or separate air conditioner: "Heat" would switch on the wrong equipment.
//
// Board:   "ESP32 Dev Module", ESP32 core 3.x        Serial Monitor: 115200 baud
// Library: "GFX Library for Arduino" 1.7.0 (the GC9B72 screen driver is in this folder)
// Room sensor: the room_sensor sketch on an ESP32-C3 Super Mini, paired in Settings > Room sensor
//
// Never connect USB while the board is powered from 24 VAC.
// For the wall, config.h must have BENCH_MODE 0 and RELAYS_ENABLED 1. For desk tests, BENCH_MODE 1 and CN1 empty.

#include <Arduino_GFX_Library.h>
#include <Preferences.h>
#include <Wire.h>
#include <algorithm>
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "nvs_flash.h"
#include "Arduino_GC9B72.h"
#include "pins.h"
#include "config.h"
#include "control.h"
#include "ui.h"
#include "encoder.h"
#include "aht20.h"
#include "wifi_link.h"
#include "room_link.h"

Arduino_DataBus *bus = new Arduino_ESP32SPI(PIN_TFT_DC, PIN_TFT_CS, PIN_TFT_SCK, PIN_TFT_MOSI, PIN_TFT_MISO);
Arduino_GFX *gfx = new Arduino_GC9B72(bus, PIN_TFT_RST, 0, false, SCREEN, SCREEN);

Canvas canvas;
Settings settings;
Ui ui(settings);
Controller control({BOOT_DELAY_MS, MIN_OFF_MS, MIN_RUN_MS, VALVE_SETTLE_MS, SWING_C, VALVE_ON_IN_COOL,
                    HEAT_CUTOFF_C, COOL_CUTOFF_C});
Aht20 sensor;
Preferences prefs;

bool simulate = false;          // bench only: no sensor was found, so pretend to have a room
float simTempC = 22.0f;

// ---------------------------------------------------------------- relays

void relaysOffAtBoot() {
  for (uint8_t p : {PIN_RLY_Y, PIN_RLY_WOB, PIN_RLY_G, PIN_RLY_SPARE}) {
    digitalWrite(p, LOW);
    pinMode(p, OUTPUT);
    digitalWrite(p, LOW);
  }
}

void applyRelays(const Relays &r) {
#if RELAYS_ENABLED
  if (!r.comp) digitalWrite(PIN_RLY_Y, LOW);      // the compressor is always first off...
  digitalWrite(PIN_RLY_WOB, r.valve ? HIGH : LOW);
  digitalWrite(PIN_RLY_G, r.fan ? HIGH : LOW);
  if (r.comp) digitalWrite(PIN_RLY_Y, HIGH);      // ...and last on
#else
  (void)r;                                        // pins stay LOW from relaysOffAtBoot()
#endif
}

// ---------------------------------------------------------------- clean start

// Erases everything saved (once per CLEAN_START_ID, or after Factory reset). Runs before Wi-Fi and settings start.
void cleanStartIfNeeded() {
  Preferences p;
  if (!p.begin("install", false)) return;                       // can't tell: keep the settings
  const bool done = p.getUChar("clean", 0) == CLEAN_START_ID;
  p.end();
  if (done) return;
  nvs_flash_deinit();
  nvs_flash_erase();
  nvs_flash_init();
  p.begin("install", false);
  p.putUChar("clean", CLEAN_START_ID);
  p.end();
  Serial.println("Clean start: Wi-Fi, room sensor and settings erased");
}

void factoryReset() {
  relaysOffAtBoot();
  Serial.println("Factory reset");
  Preferences p;
  p.begin("install", false);
  p.putUChar("clean", 0);                                       // the next start erases everything
  p.end();
  delay(100);
  ESP.restart();                                                // starts with the full compressor wait
}

// ---------------------------------------------------------------- saved settings

constexpr uint8_t SETTINGS_VERSION = 1;

void loadSettings() {
  prefs.begin("thermostat", false);
  if (prefs.getUChar("ver", 0) == SETTINGS_VERSION) {
    settings.mode        = (Mode)prefs.getUChar("mode", 0);
    settings.fan         = (FanMode)prefs.getUChar("fan", 0);
    settings.fahrenheit  = prefs.getBool("f", false);
    settings.knobReverse = prefs.getBool("rev", false);
    settings.bright      = prefs.getUChar("bright", 80);
    settings.idle        = prefs.getUChar("idle", 10);
    settings.dimAfter    = prefs.getUChar("dim", 1);
    settings.offset      = prefs.getChar("offset", 0);
    settings.source      = (Source)prefs.getUChar("src", 0);
    settings.heatC       = prefs.getFloat("heat", 21.0f);
    settings.coolC       = prefs.getFloat("cool", 24.0f);
  }
  settings.sanitize();
}

void saveSettings() {
  prefs.putUChar("mode", (uint8_t)settings.mode);
  prefs.putUChar("fan", (uint8_t)settings.fan);
  prefs.putBool("f", settings.fahrenheit);
  prefs.putBool("rev", settings.knobReverse);
  prefs.putUChar("bright", settings.bright);
  prefs.putUChar("idle", settings.idle);
  prefs.putUChar("dim", settings.dimAfter);
  prefs.putChar("offset", settings.offset);
  prefs.putUChar("src", (uint8_t)settings.source);
  prefs.putFloat("heat", settings.heatC);
  prefs.putFloat("cool", settings.coolC);
  prefs.putUChar("ver", SETTINGS_VERSION);
}

// ---------------------------------------------------------------- screen

constexpr int TILE = 60, TILES = SCREEN / TILE, STRIPS = SCREEN / STRIP_H;
uint32_t tileHash[STRIPS][TILES];
uint32_t slowestDrawMs = 0;                                     // since the last log line

// Draws strip by strip and only sends the parts that changed, so there is no flicker.
void render(const Live &live) {
  const uint32_t t0 = millis();
  for (int s = 0; s < STRIPS; s++) {
    canvas.start(s * STRIP_H, 0x0000);
    ui.draw(canvas, live);
    int first = -1, last = -1;
    for (int t = 0; t < TILES; t++) {
      uint32_t h = 2166136261u;
      for (int y = 0; y < STRIP_H; y++) {
        const uint16_t *p = canvas.buf + y * SCREEN + t * TILE;
        for (int x = 0; x < TILE; x++) h = (h ^ p[x]) * 16777619u;
      }
      if (h != tileHash[s][t]) {
        tileHash[s][t] = h;
        if (first < 0) first = t;
        last = t;
      }
    }
    if (first < 0) continue;
    const int x0 = first * TILE, w = (last - first + 1) * TILE;
    if (w < SCREEN)                                             // pack the changed columns together
      for (int y = 0; y < STRIP_H; y++) memmove(canvas.buf + y * w, canvas.buf + y * SCREEN + x0, w * 2);
#if SCREEN_FLIPPED
    // Reversing the pixel order turns the block by 180 degrees; its position is mirrored to match.
    std::reverse(canvas.buf, canvas.buf + w * STRIP_H);
    gfx->draw16bitRGBBitmap(SCREEN - x0 - w, SCREEN - (s + 1) * STRIP_H, canvas.buf, w, STRIP_H);
#else
    gfx->draw16bitRGBBitmap(x0, s * STRIP_H, canvas.buf, w, STRIP_H);
#endif
  }
  slowestDrawMs = max(slowestDrawMs, (uint32_t)(millis() - t0));
}

void fadeBacklight(uint32_t now) {
  static float level = 0;
  static uint32_t last = 0;
  static int lastDuty = -1;
  if (now - last < 10) return;
  const float step = min((now - last) * 0.25f, 8.0f);           // full range in about 0.4 s
  last = now;
  const float goal = ui.backlight();
  level += constrain(goal - level, -step, step);
  int duty = (int)lroundf(level * level * 1023 / 10000.0f);     // squared: looks even to the eye
  if (goal > 0 && duty < 3) duty = 3;
  if (duty != lastDuty) { ledcWrite(PIN_TFT_BL, duty); lastDuty = duty; }
}

// ---------------------------------------------------------------- main

static uint64_t nowMs64() { return (uint64_t)esp_timer_get_time() / 1000; }

void logState(const Live &l) {
  static const char *NAMES[] = {"startup", "off", "idle", "wait-heat", "wait-cool", "heating", "cooling", "SENSOR FAULT", "SAFETY CUTOFF"};
  Serial.printf("[%lus] %s wait=%lus temp=%.2f%s set=%.1f | Y=%d W/O/B=%d G=%d%s | knob=%ld presses=%lu draw=%lums heap=%u\n",
                (unsigned long)l.uptimeS, NAMES[(int)l.status], (unsigned long)l.waitS,
                l.tempValid ? l.tempC : NAN, l.used == Source::Room ? "(room)" : l.used == Source::Average ? "(average)" : l.simulated ? "(sim)" : "", settings.target(),
                l.relays.comp, l.relays.valve, l.relays.fan, RELAYS_ENABLED ? "" : " (relays disabled)",
                (long)knob::detents, (unsigned long)knob::presses, (unsigned long)slowestDrawMs, (unsigned)ESP.getFreeHeap());
  slowestDrawMs = 0;
}

void setup() {
  relaysOffAtBoot();                                            // before anything else

  Serial.begin(115200);
  delay(100);
  Serial.printf("\nSmart thermostat v%s  bench=%d relays=%d  reset reason=%d\n",
                FW_VERSION, BENCH_MODE, RELAYS_ENABLED, (int)esp_reset_reason());

#if BENCH_MODE && RELAYS_ENABLED
  Serial.println("BENCH TEST WITH LIVE RELAYS: waits are only 10 s. Nothing may be connected to CN1.");
#endif

  esp_task_wdt_config_t wdt = {};                               // restarts the ESP32 if the program freezes
  wdt.timeout_ms = 8000;
  wdt.trigger_panic = true;
  if (esp_task_wdt_reconfigure(&wdt) != ESP_OK) esp_task_wdt_init(&wdt);
  esp_task_wdt_add(NULL);

  cleanStartIfNeeded();
  loadSettings();
  control.begin(nowMs64());

  ledcAttach(PIN_TFT_BL, 5000, 10);
  ledcWrite(PIN_TFT_BL, 0);
  if (!gfx->begin(20000000)) Serial.println("ERROR: display did not start");
  gfx->fillScreen(0x0000);

  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, 100000);
  Wire.setTimeOut(20);
  sensor.begin();
  knob::begin();
  ui.begin(millis());
  wifi_link::begin();
  room_link::begin();
}

void loop() {
  esp_task_wdt_reset();
  const uint32_t now = millis();
  bool redraw = false;

  // Knob
  static int32_t lastDetents = 0;
  static uint32_t lastPresses = 0;
  const int32_t d = knob::detents;
  const uint32_t p = knob::presses;
  if (d != lastDetents) { ui.turn(now, d - lastDetents); lastDetents = d; redraw = true; }
  if (p != lastPresses) { ui.press(now); lastPresses = p; redraw = true; }
  const RoomInfo room = room_link::info(now);
  ui.tick(now, wifi_link::info().state, room);

  if (ui.takeFactoryReset()) factoryReset();

  // Wi-Fi and the phone
  switch (ui.takeWifiAsk()) {
    case Ui::WifiAsk::Open:  wifi_link::openSetup(now); break;
    case Ui::WifiAsk::Close: wifi_link::closeSetup(now); break;
    case Ui::WifiAsk::None:  break;
  }
  wifi_link::tick(now);
  switch (ui.takeRoomAsk()) {
    case Ui::RoomAsk::Pair:   room_link::startPairing(now); break;
    case Ui::RoomAsk::Cancel: room_link::stopPairing(); break;
    case Ui::RoomAsk::None:   break;
  }
  room_link::tick(now);
  char form[256];
  while (wifi_link::takeForm(form, sizeof form))
    if (applyForm(settings, form)) { ui.remoteChanged(); redraw = true; Serial.printf("Phone: %s\n", form); }

  // Temperature
  sensor.tick();
#if BENCH_MODE
  if (!simulate && !sensor.everFound && now > 5000) {
    simulate = true;
    Serial.println("No sensor found: using a simulated room temperature");
  }
  if (simulate && sensor.everFound) simulate = false;
  static uint32_t simAt = 0;
  if (simulate && now - simAt >= 1000) {
    simAt = now;
    if (control.status() == Status::Heating) simTempC += 0.1f;
    else if (control.status() == Status::Cooling) simTempC -= 0.1f;
    else simTempC += constrain(22.0f - simTempC, -0.02f, 0.02f);
  }
#endif

  Live live;
  live.simulated  = simulate;
  live.localValid = simulate || sensor.valid;
  live.localC     = (simulate ? simTempC : sensor.tempC) + settings.offset * 0.1f;   // the correction is for this sensor only
  live.humidity   = simulate ? 45 : sensor.humidity;
  live.room       = room;
  const TempChoice used = chooseTemp(settings.source, live.localValid, live.localC, room);
  live.tempValid = used.valid;
  live.tempC     = used.c;
  live.used      = used.used;
  live.roomLost  = used.roomLost;
  live.ownLost   = used.ownLost;
  static bool wasLost = false;
  if (used.roomLost != wasLost) {
    wasLost = used.roomLost;
    Serial.println(wasLost ? "No recent room sensor reading: using the thermostat's own sensor"
                           : "Room sensor back: using it again");
  }

  // Heating and cooling
  control.tick(nowMs64(), {settings.mode, settings.fan, settings.target(), live.tempC, live.tempValid, ui.holdStart(),
                            used.hottest, used.coldest});
  applyRelays(control.relays());
  static bool wasRunning = false;
  if (control.relays().comp && !wasRunning) ui.systemStarted(now);
  wasRunning = control.relays().comp;

  live.status = control.status();
  live.waitS = control.waitSeconds();
  live.relays = control.relays();
  live.bench = BENCH_MODE;
  live.relaysEnabled = RELAYS_ENABLED;
  live.uptimeS = (uint32_t)(nowMs64() / 1000);
  live.version = FW_VERSION;
  live.net = &wifi_link::info();
  wifi_link::publish(settings, live);

  // Screen
  static uint32_t drawnAt = 0;
  fadeBacklight(now);
  if (redraw || now - drawnAt >= 250) { drawnAt = now; render(live); }

  // Save 2 s after the last change, to spare the flash memory
  static uint32_t changedAt = 0;
  static bool unsaved = false;
  if (ui.takeChanged()) { changedAt = now; unsaved = true; }
  if (unsaved && now - changedAt >= 2000) { unsaved = false; saveSettings(); Serial.println("Settings saved"); }

  // Serial Monitor: every change, and every 10 s
  static Relays shown;
  auto relayLog = [](const char *name, bool was, bool is) {
    if (was != is) Serial.printf("RELAY %s %s\n", name, is ? "ON" : "off");
  };
  relayLog("RLY1 (W/O/B valve)", shown.valve, live.relays.valve);
  relayLog("RLY2 (Y compressor)", shown.comp, live.relays.comp);
  relayLog("RLY3 (G fan)", shown.fan, live.relays.fan);
  shown = live.relays;
  static Status loggedStatus = Status::Startup;
  static uint32_t loggedAt = 0;
  if (live.status != loggedStatus || now - loggedAt >= 10000) { loggedStatus = live.status; loggedAt = now; logState(live); }

  delay(2);
}
