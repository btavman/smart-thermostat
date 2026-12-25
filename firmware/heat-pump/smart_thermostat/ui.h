// ui.h — pages, knob behaviour and drawing. Plain C++ so it can be tested on a PC.
#pragma once
#include "canvas.h"
#include "control.h"
#include "net_info.h"
#include "room_info.h"

constexpr uint16_t DIM_SECONDS[] = {15, 30, 60, 120, 300};
constexpr int DIM_COUNT = sizeof(DIM_SECONDS) / sizeof(DIM_SECONDS[0]);

// Moves a target by whole steps (0.5 °C or 1 °F) and keeps it inside the allowed range. 0 = only round it.
float stepTarget(bool fahrenheit, float c, int clicks);

enum class Source : uint8_t { Thermostat, Room, Average };   // which sensor controls the heating and cooling

struct Settings {            // everything that survives a power cut
  Mode    mode        = Mode::Off;
  FanMode fan         = FanMode::Auto;
  bool    fahrenheit  = false;
  bool    knobReverse = false;
  uint8_t bright      = 80;  // %
  uint8_t idle        = 10;  // %, 0 = screen off
  uint8_t dimAfter    = 1;   // index into DIM_SECONDS
  int8_t  offset      = 0;   // correction for the thermostat's own sensor, tenths of °C
  Source  source      = Source::Thermostat;
  float   heatC       = 21.0f;
  float   coolC       = 24.0f;

  void sanitize();
  float target() const { return mode == Mode::Cool ? coolC : heatC; }
};

// The temperature that controls the heating and cooling.
// Room sensor needed but silent for 10 minutes: the thermostat's own sensor takes over (roomLost).
// Average chosen but the thermostat's own sensor failed: the room sensor takes over (ownLost).
struct TempChoice {
  bool valid; float c; Source used; bool roomLost, ownLost;
  float hottest, coldest;    // of the thermostat's own sensor and, if it is chosen, the room sensor. NaN = none
};
TempChoice chooseTemp(Source src, bool localValid, float localC, const RoomInfo &room);

struct Live {                // what the screen shows about the system
  Status   status = Status::Startup;
  uint32_t waitS = 0;
  Relays   relays;
  bool     tempValid = false;
  float    tempC = 0, humidity = 0;      // the temperature in control (see chooseTemp)
  Source   used = Source::Thermostat;     // where tempC really comes from
  bool     roomLost = false, ownLost = false;
  bool     localValid = false;            // the thermostat's own sensor
  float    localC = 0;
  RoomInfo room;
  bool     simulated = false, bench = false, relaysEnabled = true;
  uint32_t uptimeS = 0;
  const char *version = "";
  const NetInfo *net = nullptr;
};

class Ui {
public:
  Settings &s;
  explicit Ui(Settings &settings) : s(settings) {}

  void begin(uint32_t now) { lastInput = now; }
  void turn(uint32_t now, int clicks);
  void press(uint32_t now);
  void tick(uint32_t now, Net wifi, const RoomInfo &room);   // timeouts
  void remoteChanged();                    // settings were just changed from the phone
  void systemStarted(uint32_t now);        // heating or cooling just started: light up the screen
  void draw(Canvas &c, const Live &l) const;

  // While a temperature is being chosen, the control logic must not start a new run
  bool holdStart() const { return screen == Screen::SetTemp; }
  uint8_t backlight() const;               // %
  bool takeChanged() { bool c = changed; changed = false; return c; }

  enum class WifiAsk : uint8_t { None, Open, Close };          // what the user asked the Wi-Fi setup to do
  WifiAsk takeWifiAsk() { WifiAsk a = ask; ask = WifiAsk::None; return a; }

  enum class RoomAsk : uint8_t { None, Pair, Cancel };         // what the user asked the room sensor pairing to do
  bool takeFactoryReset() { bool r = eraseAsk; eraseAsk = false; return r; }
  RoomAsk takeRoomAsk() { RoomAsk a = roomAsk; roomAsk = RoomAsk::None; return a; }

private:
  enum class Screen : uint8_t { Pages, SetTemp, List, Edit, Info, Wifi, Room, Source, Erase };
  enum Page : uint8_t { HOME, HEAT, COOL, OFF, FAN, SETTINGS, PAGE_COUNT };
  enum Item : uint8_t { UNITS, BRIGHT, IDLE, DIM, OFFSET, KNOB, SOURCE, ROOM, WIFI, INFO, ERASE, BACK, ITEM_COUNT };

  Screen screen = Screen::Pages;
  uint8_t page = HOME, item = UNITS;
  bool awake = true, waking = false, changed = false;
  bool setupChoice = false;                // Wi-Fi screen: false = Back, true = Set up
  bool pairChoice = false;                 // Room sensor screen: false = Back, true = Pair
  bool eraseChoice = false, eraseAsk = false;   // Factory reset screen: false = Back, true = Erase
  RoomInfo room;
  RoomAsk roomAsk = RoomAsk::None;
  Net net = Net::NotSet;
  WifiAsk ask = WifiAsk::None;
  Source pick = Source::Thermostat;        // Temperature from screen: the highlighted choice
  bool lit = false;                        // screen lit by systemStarted() at litAt
  uint32_t lastInput = 0, wokeAt = 0, litAt = 0;
  float draftC = 21.0f;

  bool wake(uint32_t now);
  void openTemp();
  void saveTemp();
  void goHome();
  float stepTemp(float c, int clicks) const { return stepTarget(s.fahrenheit, c, clicks); }
  void editItem(int clicks);
  void itemText(uint8_t i, char *out, int n) const;
  void fmtTemp(float c, char *out, int n) const;

  void drawHome(Canvas &c, const Live &l) const;
  void drawPage(Canvas &c) const;
  void drawSetTemp(Canvas &c, const Live &l) const;
  void drawList(Canvas &c) const;
  void drawInfo(Canvas &c, const Live &l) const;
  void drawWifi(Canvas &c, const NetInfo &n) const;
  void drawRoom(Canvas &c) const;
  void drawErase(Canvas &c) const;
  void drawSource(Canvas &c, const Live &l) const;
  void roomText(const RoomInfo &r, char *out, int n) const;
};
