#include "ui.h"
#include "config.h"
#include "assets.h"
#include <stdio.h>
#include <string.h>

static const uint32_t RETURN_MS = 15000;       // back to Home after this long without input
static const uint32_t WAKE_IGNORE_MS = 400;    // ignore the rest of the turn that woke the screen

static const uint16_t BG = 0x0000, WHITE = rgb(255, 255, 255), SOFT = rgb(165, 168, 176), FAINT = rgb(105, 108, 116),
                      TRACK = rgb(44, 46, 52), ORANGE = rgb(255, 120, 30), BLUE = rgb(60, 150, 255),
                      TEAL = rgb(60, 205, 170), RED = rgb(255, 80, 70), AMBER = rgb(255, 190, 60);

static float toF(float c) { return c * 1.8f + 32; }
static float toC(float f) { return (f - 32) / 1.8f; }
template <class T> static T limit(T v, T a, T b) { return v < a ? a : (v > b ? b : v); }
static float limitTarget(float c) { return c >= TARGET_MIN_C ? (c <= TARGET_MAX_C ? c : TARGET_MAX_C) : TARGET_MIN_C; }

void Settings::sanitize() {
  if (mode > Mode::Cool) mode = Mode::Off;
  if (fan > FanMode::On) fan = FanMode::Auto;
  bright = limit<uint8_t>(bright, 10, 100);
  idle = limit<uint8_t>(idle, 0, 50);
  if (dimAfter >= DIM_COUNT) dimAfter = 1;
  offset = limit<int8_t>(offset, -50, 50);
  if (source > Source::Average) source = Source::Thermostat;
  heatC = limitTarget(heatC);                  // also turns NaN into a valid number
  coolC = limitTarget(coolC);
}

TempChoice chooseTemp(Source src, bool localValid, float localC, const RoomInfo &room) {
  localValid = localValid && plausibleTemp(localC);
  const float own = localValid ? localC : NAN;
  if (src == Source::Thermostat) return {localValid, localC, Source::Thermostat, false, false, own, own};
  if (!room.fresh())             return {localValid, localC, Source::Thermostat, true, false, own, own};
  const float r = room.tempC, hot = fmaxf(own, r), cold = fminf(own, r);        // these ignore a NaN
  if (src == Source::Room)       return {true, r, Source::Room, false, false, hot, cold};
  if (!localValid)               return {true, r, Source::Room, false, true, hot, cold};
  return {true, (localC + r) / 2, Source::Average, false, false, hot, cold};
}

// ---------------------------------------------------------------- input

bool Ui::wake(uint32_t now) {                  // true = this input only woke the screen
  lastInput = now;
  if (!awake) { awake = waking = true; wokeAt = now; return true; }
  if (waking && now - wokeAt < WAKE_IGNORE_MS) return true;
  waking = false;
  return false;
}

void Ui::goHome() { screen = Screen::Pages; page = HOME; }

void Ui::openTemp() { draftC = s.target(); screen = Screen::SetTemp; }

void Ui::saveTemp() {
  float &t = (s.mode == Mode::Cool) ? s.coolC : s.heatC;
  if (t != draftC) { t = draftC; changed = true; }
}

float stepTarget(bool fahrenheit, float c, int clicks) {
  if (fahrenheit) return limitTarget(toC(roundf(toF(c)) + clicks));
  return limitTarget((roundf(c * 2) + clicks) / 2);
}

void Ui::turn(uint32_t now, int clicks) {
  if (clicks == 0 || wake(now)) return;
  if (s.knobReverse) clicks = -clicks;
  switch (screen) {
    case Screen::Pages:   page = (uint8_t)(((page + clicks) % PAGE_COUNT + PAGE_COUNT) % PAGE_COUNT); break;
    case Screen::SetTemp: draftC = stepTemp(draftC, clicks); break;
    case Screen::List:    item = (uint8_t)(((item + clicks) % ITEM_COUNT + ITEM_COUNT) % ITEM_COUNT); break;
    case Screen::Edit:    editItem(clicks); break;
    case Screen::Info:    break;
    case Screen::Wifi:    setupChoice = clicks > 0; break;
    case Screen::Room:    if (!room.pairing) pairChoice = clicks > 0; break;
    case Screen::Erase:   eraseChoice = clicks > 0; break;
    case Screen::Source:  pick = (Source)limit<int>((int)pick + clicks, 0, (int)Source::Average); break;
  }
}

void Ui::remoteChanged() {
  changed = true;
  if (screen != Screen::SetTemp) return;
  if (s.mode == Mode::Off) goHome(); else draftC = s.target();
}

void Ui::systemStarted(uint32_t now) {         // does not count as input: open screens still close on time
  awake = lit = true;
  litAt = now;
}

void Ui::press(uint32_t now) {
  if (wake(now)) return;
  switch (screen) {
    case Screen::Pages:
      switch (page) {
        case HOME: if (s.mode == Mode::Off) page = HEAT; else openTemp(); break;
        case HEAT:
        case COOL: {
          Mode m = (page == HEAT) ? Mode::Heat : Mode::Cool;
          if (s.mode != m) { s.mode = m; changed = true; }
          openTemp();
          break;
        }
        case OFF: if (s.mode != Mode::Off) { s.mode = Mode::Off; changed = true; } goHome(); break;
        case FAN: s.fan = (s.fan == FanMode::On) ? FanMode::Auto : FanMode::On; changed = true; break;
        case SETTINGS: screen = Screen::List; item = UNITS; break;
      }
      break;
    case Screen::SetTemp: saveTemp(); goHome(); break;
    case Screen::List:
      if (item == BACK) screen = Screen::Pages;
      else if (item == INFO) screen = Screen::Info;
      else if (item == ERASE) { screen = Screen::Erase; eraseChoice = false; }
      else if (item == WIFI) { screen = Screen::Wifi; setupChoice = net == Net::NotSet; }
      else if (item == ROOM) { screen = Screen::Room; pairChoice = !room.paired; }
      else if (item == SOURCE) { screen = Screen::Source; pick = s.source; }
      else if (item == UNITS || item == KNOB) editItem(1);    // only two choices: just switch
      else screen = Screen::Edit;
      break;
    case Screen::Edit:
    case Screen::Info: screen = Screen::List; break;
    case Screen::Wifi:
      if (setupOpen(net)) { ask = WifiAsk::Close; screen = Screen::List; }
      else if (setupChoice) { ask = WifiAsk::Open; setupChoice = false; }
      else screen = Screen::List;
      break;
    case Screen::Room:
      if (room.pairing) roomAsk = RoomAsk::Cancel;
      else if (pairChoice) { roomAsk = RoomAsk::Pair; pairChoice = false; }
      else screen = Screen::List;
      break;
    case Screen::Erase:
      if (eraseChoice) { eraseAsk = true; eraseChoice = false; }
      else screen = Screen::List;
      break;
    case Screen::Source:
      if (s.source != pick) { s.source = pick; changed = true; }
      screen = Screen::List;
      break;
  }
}

void Ui::tick(uint32_t now, Net wifi, const RoomInfo &r) {
  net = wifi;
  room = r;
  if (!awake) return;
  if (screen == Screen::Wifi && setupOpen(net)) { lastInput = now; return; }   // keep the code on screen
  if (screen == Screen::Room && room.pairing) { lastInput = now; return; }   // keep the steps on screen
  const uint32_t idleMs = now - lastInput;
  const bool home = screen == Screen::Pages && page == HOME;
  const uint32_t dimMs = DIM_SECONDS[s.dimAfter] * 1000UL;
  if (lit && now - litAt >= dimMs) lit = false;
  const bool dim = idleMs >= dimMs && !lit;
  if (dim || (idleMs >= RETURN_MS && !home && screen != Screen::Info && screen != Screen::Wifi &&
                 screen != Screen::Room)) {
    if (screen == Screen::SetTemp) saveTemp();
    goHome();
  }
  if (dim) awake = false;
}

void Ui::editItem(int clicks) {
  switch (item) {
    case UNITS:
      s.fahrenheit = !s.fahrenheit;
      s.heatC = stepTemp(s.heatC, 0);                         // move both targets to the new unit's steps
      s.coolC = stepTemp(s.coolC, 0);
      break;
    case BRIGHT: s.bright = (uint8_t)limit<int>(s.bright + clicks * 5, 10, 100); break;
    case IDLE:   s.idle = (uint8_t)limit<int>(s.idle + clicks * 5, 0, 50); break;
    case DIM:    s.dimAfter = (uint8_t)limit<int>(s.dimAfter + clicks, 0, DIM_COUNT - 1); break;
    case OFFSET: s.offset = (int8_t)limit<int>(s.offset + clicks, -50, 50); break;
    case KNOB:   s.knobReverse = !s.knobReverse; break;
    default: return;
  }
  changed = true;
}

uint8_t Ui::backlight() const {
  if (screen == Screen::Edit && item == IDLE && s.idle > 0) return s.idle;   // show the level while choosing it
  return awake ? s.bright : s.idle;
}

// ---------------------------------------------------------------- drawing

void Ui::fmtTemp(float c, char *out, int n) const {
  if (s.fahrenheit) snprintf(out, n, "%d", (int)lroundf(toF(c)));
  else snprintf(out, n, "%.1f", c);
}

void Ui::roomText(const RoomInfo &r, char *out, int n) const {
  if (!r.paired)      snprintf(out, n, "None");
  else if (r.fresh()) { fmtTemp(r.tempC, out, n); strncat(out, DEG, n - strlen(out) - 1); }
  else if (!r.heard)  snprintf(out, n, "Waiting");
  else                snprintf(out, n, "Lost");
}

void Ui::itemText(uint8_t i, char *out, int n) const {
  out[0] = 0;
  switch (i) {
    case UNITS:  snprintf(out, n, "%s", s.fahrenheit ? DEG "F" : DEG "C"); break;
    case BRIGHT: snprintf(out, n, "%d%%", s.bright); break;
    case IDLE:   if (s.idle) snprintf(out, n, "%d%%", s.idle); else snprintf(out, n, "Off"); break;
    case DIM: {
      int d = DIM_SECONDS[s.dimAfter];
      if (d < 60) snprintf(out, n, "%d s", d); else snprintf(out, n, "%d min", d / 60);
      break;
    }
    case OFFSET: snprintf(out, n, "%+.1f" DEG, s.offset * 0.1f * (s.fahrenheit ? 1.8f : 1.0f)); break;
    case KNOB:   snprintf(out, n, "%s", s.knobReverse ? "Reversed" : "Normal"); break;
    case ROOM:
      if (room.pairing) snprintf(out, n, "Pairing"); else roomText(room, out, n);
      break;
    case WIFI:   snprintf(out, n, "%s", net == Net::Connected ? "On" : (net == Net::Connecting ? "Searching" : "Not set")); break;
  }
}

static void badge(Canvas &c, const Live &l, int y) {
  const char *t = l.bench ? (l.simulated ? "BENCH - SIM" : "BENCH") : (l.simulated ? "SIM" : nullptr);
  if (t) c.text(F_SMALL, t, 180, y, Align::Center, AMBER);
}

void Ui::draw(Canvas &c, const Live &l) const {
  switch (screen) {
    case Screen::Pages:   if (page == HOME) drawHome(c, l); else drawPage(c); break;
    case Screen::SetTemp: drawSetTemp(c, l); break;
    case Screen::List:
    case Screen::Edit:    drawList(c); break;
    case Screen::Info:    drawInfo(c, l); break;
    case Screen::Wifi:    if (l.net) drawWifi(c, *l.net); break;
    case Screen::Room:    drawRoom(c); break;
    case Screen::Source:  drawSource(c, l); break;
    case Screen::Erase:   drawErase(c); break;
  }
  if (screen == Screen::Pages && awake)
    for (int i = 0; i < PAGE_COUNT; i++)
      c.circle(180 + (i - (PAGE_COUNT - 1) / 2.0f) * 15, 330, i == page ? 4.0f : 2.8f, i == page ? WHITE : FAINT);
}

void Ui::drawHome(Canvas &c, const Live &l) const {
  char b[40];
  uint16_t col = SOFT, ringCol = TRACK;
  const unsigned m = l.waitS / 60, sec = l.waitS % 60;
  const char *word = s.mode == Mode::Heat ? "Heating" : "Cooling";
  switch (l.status) {
    case Status::Startup:     snprintf(b, sizeof b, "Starts in %u:%02u", m, sec); col = AMBER; break;
    case Status::WaitHeat:
    case Status::WaitCool:
      col = l.status == Status::WaitHeat ? ORANGE : BLUE;
      if (l.waitS) snprintf(b, sizeof b, "%s in %u:%02u", word, m, sec);
      else         snprintf(b, sizeof b, "%s soon", word);
      break;
    case Status::Heating:     snprintf(b, sizeof b, "Heating"); col = ringCol = ORANGE; break;
    case Status::Cooling:     snprintf(b, sizeof b, "Cooling"); col = ringCol = BLUE; break;
    case Status::SensorFault: snprintf(b, sizeof b, "Sensor fault"); col = ringCol = RED; break;
    case Status::LimitStop:   snprintf(b, sizeof b, s.mode == Mode::Heat ? "Too hot - paused" : "Too cold - paused"); col = ringCol = AMBER; break;
    case Status::Off:         snprintf(b, sizeof b, "Off"); break;
    case Status::Idle:        snprintf(b, sizeof b, s.mode == Mode::Heat ? "Heat - idle" : "Cool - idle"); break;
  }
  c.ring(166, 176, 0, 360, ringCol);
  badge(c, l, 46);
  c.text(F_TEXT, b, 180, 84, Align::Center, col);

  if (l.tempValid) fmtTemp(l.tempC, b, sizeof b); else snprintf(b, sizeof b, "--");
  const int tw = Canvas::width(F_HUGE, b);
  c.text(F_HUGE, b, 180, 170, Align::Center, l.tempValid ? WHITE : FAINT);
  if (l.tempValid) c.text(F_BIG, DEG, 180 + tw / 2, 170 - F_HUGE.cap / 2 + F_BIG.cap / 2, Align::Left, SOFT);

  if (s.mode != Mode::Off) {
    char t[12];
    fmtTemp(s.target(), t, sizeof t);
    snprintf(b, sizeof b, "Set to %s" DEG, t);
    c.text(F_TEXT, b, 180, 248, Align::Center, WHITE);
  }
  const char *fan = s.fan == FanMode::On ? "Fan on" : (l.relays.fan ? "Fan running" : "Fan auto");
  const int y = s.mode != Mode::Off ? 284 : 260;
  if (l.roomLost) {
    if (!l.room.paired) c.text(F_SMALL, "No room sensor paired", 180, y, Align::Center, AMBER);
    else if (l.room.heard) c.text(F_SMALL, "Room sensor lost", 180, y, Align::Center, AMBER);
    else c.text(F_SMALL, "Waiting for room sensor", 180, y, Align::Center, SOFT);
  }
  else if (l.ownLost) c.text(F_SMALL, "Thermostat sensor lost", 180, y, Align::Center, AMBER);
  else {
    if (l.used == Source::Room) snprintf(b, sizeof b, "Room sensor   %s", fan);
    else if (l.used == Source::Average) snprintf(b, sizeof b, "Average   %s", fan);
    else if (l.tempValid) snprintf(b, sizeof b, "%d%% RH   %s", (int)lroundf(l.humidity), fan);
    else snprintf(b, sizeof b, "%s", fan);
    c.text(F_SMALL, b, 180, y, Align::Center, SOFT);
  }
}

void Ui::drawPage(Canvas &c) const {
  char b[40] = "", t[12];
  const Icon *ic = &I_GEAR;
  const char *title = "Settings", *hint = "Press to open";
  uint16_t col = SOFT;
  bool active = false;
  switch (page) {
    case HEAT:
    case COOL: {
      const bool h = page == HEAT;
      ic = h ? &I_FLAME : &I_SNOW;
      title = h ? "Heat" : "Cool";
      col = h ? ORANGE : BLUE;
      active = s.mode == (h ? Mode::Heat : Mode::Cool);
      fmtTemp(h ? s.heatC : s.coolC, t, sizeof t);
      snprintf(b, sizeof b, active ? "On, set to %s" DEG : "Set to %s" DEG, t);
      hint = active ? "Press to adjust" : "Press to turn on";
      break;
    }
    case OFF:
      ic = &I_POWER; title = "Off"; col = RED;
      active = s.mode == Mode::Off;
      snprintf(b, sizeof b, active ? "System is off" : "Stop heat and cool");
      hint = active ? "" : "Press to turn off";
      break;
    case FAN:
      ic = &I_FAN; title = "Fan"; col = TEAL;
      active = s.fan == FanMode::On;
      snprintf(b, sizeof b, active ? "Always on" : "Auto");
      hint = active ? "Press for auto" : "Press for always on";
      break;
    default: snprintf(b, sizeof b, "Screen, units, info"); break;
  }
  c.ring(166, 176, 0, 360, active ? col : TRACK);
  c.icon(*ic, 180, 104, col);
  c.text(F_MED, title, 180, 182, Align::Center, WHITE);
  c.text(F_TEXT, b, 180, 224, Align::Center, active ? col : SOFT);
  c.text(F_SMALL, hint, 180, 272, Align::Center, FAINT);
}

void Ui::drawSetTemp(Canvas &c, const Live &l) const {
  const uint16_t col = s.mode == Mode::Cool ? BLUE : ORANGE;
  const float A0 = -135, A1 = 135;
  auto angle = [&](float v) {
    return A0 + (A1 - A0) * limit((v - TARGET_MIN_C) / (TARGET_MAX_C - TARGET_MIN_C), 0.0f, 1.0f);
  };
  c.ring(162, 176, A0, A1, TRACK);
  c.ring(162, 176, A0, angle(draftC), col);
  if (l.tempValid) {                                          // white dot = room temperature now
    const float a = angle(l.tempC) * 0.0174533f;
    c.circle(180 + 169 * sinf(a), 180 - 169 * cosf(a), 5, WHITE);
  }
  c.text(F_TEXT, s.mode == Mode::Cool ? "Cool to" : "Heat to", 180, 96, Align::Center, col);
  char b[24], t[12];
  fmtTemp(draftC, b, sizeof b);
  c.text(F_BIG, b, 180, 176, Align::Center, WHITE);
  const float less = stepTemp(draftC, -1), more = stepTemp(draftC, 1);
  if (less < draftC - 0.1f) { fmtTemp(less, b, sizeof b); c.text(F_TEXT, b, 52, 176, Align::Center, SOFT); }
  if (more > draftC + 0.1f) { fmtTemp(more, b, sizeof b); c.text(F_TEXT, b, 308, 176, Align::Center, SOFT); }
  if (l.tempValid) {
    fmtTemp(l.tempC, t, sizeof t);
    snprintf(b, sizeof b, "Now %s" DEG, t);
    c.text(F_TEXT, b, 180, 254, Align::Center, SOFT);
  }
  c.text(F_SMALL, "Press to save", 180, 300, Align::Center, FAINT);
}

void Ui::drawList(Canvas &c) const {
  static const char *NAMES[ITEM_COUNT] = {"Units",      "Brightness", "Dimmed",      "Dim after",
                                          "Correction", "Knob",       "Temperature from", "Room sensor",
                                          "Wi-Fi",      "System info", "Factory reset", "Back"};
  const bool edit = screen == Screen::Edit;
  c.ring(166, 176, 0, 360, TRACK);
  c.text(F_SMALL, "Settings", 180, 44, Align::Center, FAINT);
  c.pill(28, 158, 304, 44, edit ? TEAL : TRACK);
  char v[16];
  for (int d = -2; d <= 2; d++) {
    const int i = (item + d + ITEM_COUNT) % ITEM_COUNT;       // the list goes round
    itemText((uint8_t)i, v, sizeof v);
    const int y = 180 + d * 46, far = d < 0 ? -d : d;
    const uint16_t col = far == 2 ? FAINT : (far == 1 ? SOFT : (edit ? BG : WHITE));
    const Font &f = far ? F_SMALL : F_TEXT;
    const int in = far == 2 ? 72 : (far == 1 ? 56 : 46);
    if (v[0]) { c.text(f, NAMES[i], in, y, Align::Left, col); c.text(f, v, SCREEN - in, y, Align::Right, col); }
    else c.text(f, NAMES[i], 180, y, Align::Center, col);
  }
  c.text(F_SMALL, edit ? "Press to save" : "", 180, 318, Align::Center, FAINT);
}

void Ui::drawInfo(Canvas &c, const Live &l) const {
  char b[40], t[12];
  c.ring(166, 176, 0, 360, TRACK);
  c.text(F_TEXT, "System info", 180, 62, Align::Center, WHITE);
  int y = 106;
  auto row = [&](const char *k, const char *v, uint16_t col) {
    c.text(F_SMALL, k, 56, y, Align::Left, SOFT);
    c.text(F_SMALL, v, 304, y, Align::Right, col);
    y += 33;
  };
  auto onOff = [&](const char *k, bool on) { row(k, on ? "On" : "Off", on ? TEAL : WHITE); };
  if (!l.localValid)     row("Thermostat", "No reading", RED);
  else if (l.simulated) row("Thermostat", "Simulated", AMBER);
  else {
    fmtTemp(l.localC, t, sizeof t);
    snprintf(b, sizeof b, "%s" DEG "  %d%%", t, (int)lroundf(l.humidity));
    row("Thermostat", b, TEAL);
  }
  onOff("Compressor (Y)", l.relays.comp);
  onOff("Valve (W/O/B)", l.relays.valve);
  onOff("Fan (G)", l.relays.fan);
  row("Relays", l.relaysEnabled ? "Enabled" : "Disabled", l.relaysEnabled ? WHITE : AMBER);
  const unsigned min = l.uptimeS / 60;
  if (min >= 1440) snprintf(b, sizeof b, "%ud %uh", min / 1440, min / 60 % 24);
  else snprintf(b, sizeof b, "%uh %um", min / 60, min % 60);
  row("Uptime", b, WHITE);
  snprintf(b, sizeof b, "v%s", l.version);
  c.text(F_SMALL, b, 180, 312, Align::Center, FAINT);
}

// Network names can be long: cut them to fit
static void textFit(Canvas &c, const Font &f, const char *s, int y, int maxW, uint16_t col) {
  char b[40];
  snprintf(b, sizeof b, "%s", s);
  for (int n = (int)strlen(b); n > 3 && Canvas::width(f, b) > maxW; n--) snprintf(b + n - 3, 4, "...");
  c.text(f, b, 180, y, Align::Center, col);
}

static void drawQr(Canvas &c, const QrCode &q, int cy) {
  const int px = 5, quiet = 4 * px, side = q.size * px, x = 180 - side / 2, y = cy - side / 2;
  if (!q.size) return;
  c.rect(x - quiet, y - quiet, side + 2 * quiet, side + 2 * quiet, WHITE);
  for (int j = 0; j < q.size; j++)
    for (int i = 0; i < q.size; i++) if (q.get(i, j)) c.rect(x + i * px, y + j * px, px, px, BG);
}

void Ui::drawWifi(Canvas &c, const NetInfo &n) const {
  c.ring(166, 176, 0, 360, TRACK);
  if (n.state == Net::Setup || n.state == Net::Failed) {
    char b[32];
    const bool bad = n.state == Net::Failed;
    c.text(F_SMALL, bad ? "Not connected" : "Scan with your phone", 180, 49, Align::Center, bad ? RED : WHITE);
    drawQr(c, n.qr, 160);
    c.text(F_SMALL, n.apName, 180, 270, Align::Center, SOFT);
    snprintf(b, sizeof b, "Password %s", n.apPass);
    c.text(F_SMALL, b, 180, 294, Align::Center, SOFT);
    c.text(F_SMALL, "Press to cancel", 180, 322, Align::Center, FAINT);
    return;
  }
  if (n.state == Net::Joining) {
    c.text(F_TEXT, "Connecting to", 180, 150, Align::Center, SOFT);
    textFit(c, F_TEXT, n.ssid, 186, 290, WHITE);
    c.text(F_SMALL, "Press to cancel", 180, 322, Align::Center, FAINT);
    return;
  }
  if (n.state == Net::Connected) {
    textFit(c, F_SMALL, n.ssid, 46, 190, TEAL);
    drawQr(c, n.qr, 146);
    c.text(F_SMALL, "thermostat.local", 180, 244, Align::Center, WHITE);
    c.text(F_SMALL, n.ip, 180, 268, Align::Center, SOFT);
  } else if (n.state == Net::Connecting) {
    c.text(F_TEXT, "Looking for", 180, 130, Align::Center, SOFT);
    textFit(c, F_TEXT, n.ssid, 166, 290, WHITE);
    c.text(F_SMALL, "Heat and cool keep working", 180, 214, Align::Center, SOFT);
  } else {
    c.text(F_MED, "Wi-Fi", 180, 110, Align::Center, WHITE);
    c.text(F_TEXT, "Control the thermostat", 180, 164, Align::Center, SOFT);
    c.text(F_TEXT, "from your phone", 180, 196, Align::Center, SOFT);
  }
  c.pill(92, 289, 84, 32, setupChoice ? TRACK : TEAL);
  c.pill(184, 289, 84, 32, setupChoice ? TEAL : TRACK);
  c.text(F_SMALL, "Back", 134, 305, Align::Center, setupChoice ? SOFT : BG);
  c.text(F_SMALL, n.state == Net::NotSet ? "Set up" : "Change", 226, 305, Align::Center, setupChoice ? BG : SOFT);
}

void Ui::drawRoom(Canvas &c) const {
  char b[40], t[12];
  c.ring(166, 176, 0, 360, room.pairing ? TEAL : TRACK);
  if (room.pairing) {
    c.text(F_MED, "Pairing", 180, 78, Align::Center, TEAL);
    c.text(F_SMALL, "On the room sensor:", 180, 132, Align::Center, SOFT);
    c.text(F_TEXT, "1. Press RESET", 180, 170, Align::Center, WHITE);
    c.text(F_TEXT, "2. If it blinks slowly,", 180, 206, Align::Center, WHITE);
    c.text(F_TEXT, "press BOOT", 180, 238, Align::Center, WHITE);
    snprintf(b, sizeof b, "%u:%02u left", room.pairLeftS / 60, room.pairLeftS % 60);
    c.text(F_SMALL, b, 180, 280, Align::Center, SOFT);
    c.text(F_SMALL, "Press to cancel", 180, 316, Align::Center, FAINT);
    return;
  }
  c.text(F_SMALL, "Room sensor", 180, 52, Align::Center, FAINT);
  if (!room.paired) {
    c.text(F_TEXT, "Use the temperature", 180, 140, Align::Center, SOFT);
    c.text(F_TEXT, "of another room", 180, 172, Align::Center, SOFT);
    c.text(F_SMALL, "Pair a sensor first", 180, 220, Align::Center, FAINT);
  } else if (!room.heard) {
    c.text(F_TEXT, "Paired", 180, 136, Align::Center, TEAL);
    c.text(F_SMALL, "Waiting for a reading", 180, 176, Align::Center, SOFT);
    c.text(F_SMALL, "(up to 2 minutes)", 180, 204, Align::Center, FAINT);
  } else if (room.fault) {
    c.text(F_TEXT, "Sensor error", 180, 140, Align::Center, RED);
    c.text(F_SMALL, "Check the wires on the sensor", 180, 180, Align::Center, SOFT);
  } else {
    fmtTemp(room.tempC, b, sizeof b);
    const int tw = Canvas::width(F_HUGE, b);
    const bool ok = room.fresh();
    c.text(F_HUGE, b, 180, 146, Align::Center, ok ? WHITE : FAINT);
    c.text(F_BIG, DEG, 180 + tw / 2, 146 - F_HUGE.cap / 2 + F_BIG.cap / 2, Align::Left, SOFT);
    const unsigned m = room.ageS / 60;
    if (m == 0) snprintf(t, sizeof t, "just now");
    else if (m < 120) snprintf(t, sizeof t, "%u min ago", m);
    else snprintf(t, sizeof t, "%u h ago", m / 60);
    snprintf(b, sizeof b, "Updated %s", t);
    c.text(F_SMALL, b, 180, 228, Align::Center, ok ? SOFT : AMBER);
    const char *sig = room.rssi > -60 ? "strong" : (room.rssi > -75 ? "good" : "weak");
    snprintf(b, sizeof b, "Signal %s", sig);
    c.text(F_SMALL, b, 180, 256, Align::Center, room.rssi > -75 ? FAINT : AMBER);
  }
  c.pill(92, 289, 84, 32, pairChoice ? TRACK : TEAL);
  c.pill(184, 289, 84, 32, pairChoice ? TEAL : TRACK);
  c.text(F_SMALL, "Back", 134, 305, Align::Center, pairChoice ? SOFT : BG);
  c.text(F_SMALL, "Pair", 226, 305, Align::Center, pairChoice ? BG : SOFT);
}

void Ui::drawSource(Canvas &c, const Live &l) const {
  static const char *NAMES[] = {"Thermostat", "Room sensor", "Average"};
  c.ring(166, 176, 0, 360, TRACK);
  c.text(F_SMALL, "Temperature from", 180, 70, Align::Center, FAINT);
  for (int i = 0; i < 3; i++) {
    char v[16] = "--";
    if (i == (int)Source::Room) roomText(l.room, v, sizeof v);
    else if (l.localValid && (i == (int)Source::Thermostat || l.room.fresh())) {
      fmtTemp(chooseTemp((Source)i, true, l.localC, l.room).c, v, sizeof v);
      strncat(v, DEG, sizeof v - strlen(v) - 1);
    }
    const bool on = i == (int)pick;
    const int y = 134 + i * 46, in = on ? 46 : 56;
    const Font &f = on ? F_TEXT : F_SMALL;
    const uint16_t col = on ? WHITE : SOFT;
    if (on) c.pill(28, y - 22.0f, 304, 44, TRACK);
    c.text(f, NAMES[i], in, y, Align::Left, i == (int)s.source ? TEAL : col);      // green = in use now
    c.text(f, v, SCREEN - in, y, Align::Right, col);
  }
  c.text(F_SMALL, "Press to choose", 180, 290, Align::Center, FAINT);
}

void Ui::drawErase(Canvas &c) const {
  c.ring(166, 176, 0, 360, eraseChoice ? RED : TRACK);
  c.text(F_SMALL, "Factory reset", 180, 60, Align::Center, FAINT);
  c.text(F_TEXT, "Erase everything?", 180, 128, Align::Center, WHITE);
  c.text(F_SMALL, "Wi-Fi, room sensor", 180, 172, Align::Center, SOFT);
  c.text(F_SMALL, "and all settings", 180, 200, Align::Center, SOFT);
  c.pill(92, 289, 84, 32, eraseChoice ? TRACK : TEAL);
  c.pill(184, 289, 84, 32, eraseChoice ? RED : TRACK);
  c.text(F_SMALL, "Back", 134, 305, Align::Center, eraseChoice ? SOFT : BG);
  c.text(F_SMALL, "Erase", 226, 305, Align::Center, eraseChoice ? BG : SOFT);
}
