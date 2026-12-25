#include "web_api.h"
#include "config.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int hexDigit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

static bool decode(const char *p, const char *end, char *out, size_t n) {
  size_t k = 0;
  while (p < end) {
    char c = *p++;
    if (c == '+') c = ' ';
    else if (c == '%') {
      if (end - p < 2) return false;
      const int a = hexDigit(p[0]), b = hexDigit(p[1]);
      if (a < 0 || b < 0 || (a | b) == 0) return false;
      c = (char)(a << 4 | b);
      p += 2;
    }
    if (k + 1 >= n) return false;
    out[k++] = c;
  }
  if (!n) return false;
  out[k] = 0;
  return true;
}

bool formValue(const char *form, const char *key, char *out, size_t n) {
  const size_t kl = strlen(key);
  for (const char *p = form; *p;) {
    const char *end = strchr(p, '&');
    if (!end) end = p + strlen(p);
    if ((size_t)(end - p) > kl && !strncmp(p, key, kl) && p[kl] == '=') return decode(p + kl + 1, end, out, n);
    p = *end ? end + 1 : end;
  }
  return false;
}

static bool number(const char *v, float lo, float hi, float &out) {
  char *end;
  const float f = strtof(v, &end);
  if (end == v || *end || !(f >= lo && f <= hi)) return false;       // also rejects NaN
  out = f;
  return true;
}

static bool choice(const char *v, const char *a, const char *b, bool &isB) {
  if (!strcmp(v, a)) isB = false;
  else if (!strcmp(v, b)) isB = true;
  else return false;
  return true;
}

static const char *const SOURCES[] = {"thermostat", "room", "average"};      // same order as enum Source

static bool applyOne(Settings &s, const char *k, const char *v) {
  float f;
  bool b;
  if (!strcmp(k, "mode")) {
    if (!strcmp(v, "off")) s.mode = Mode::Off;
    else if (!strcmp(v, "heat")) s.mode = Mode::Heat;
    else if (!strcmp(v, "cool")) s.mode = Mode::Cool;
    else return false;
    return true;
  }
  if (!strcmp(k, "fan"))  { if (!choice(v, "auto", "on", b)) return false; s.fan = b ? FanMode::On : FanMode::Auto; return true; }
  if (!strcmp(k, "knob")) return choice(v, "normal", "reversed", s.knobReverse);
  if (!strcmp(k, "src"))  { 
    for (int i = 0; i < 3; i++) if (!strcmp(v, SOURCES[i])) { s.source = (Source)i; return true; }
    return false;
  }
  if (!strcmp(k, "unit")) {
    if (!choice(v, "C", "F", s.fahrenheit)) return false;
    s.heatC = stepTarget(s.fahrenheit, s.heatC, 0);
    s.coolC = stepTarget(s.fahrenheit, s.coolC, 0);
    return true;
  }
  if (!strcmp(k, "heat") || !strcmp(k, "cool")) {                     // always in °C
    if (!number(v, TARGET_MIN_C - 0.3f, TARGET_MAX_C + 0.3f, f)) return false;
    (*k == 'h' ? s.heatC : s.coolC) = stepTarget(s.fahrenheit, f, 0);
    return true;
  }
  if (!strcmp(k, "bright")) { if (!number(v, 10, 100, f)) return false; s.bright = (uint8_t)lroundf(f); return true; }
  if (!strcmp(k, "idle"))   { if (!number(v, 0, 50, f)) return false;   s.idle = (uint8_t)lroundf(f); return true; }
  if (!strcmp(k, "offset")) { if (!number(v, -5, 5, f)) return false;   s.offset = (int8_t)lroundf(f * 10); return true; }
  if (!strcmp(k, "dim")) {
    if (!number(v, 1, 3600, f)) return false;
    for (int i = 0; i < DIM_COUNT; i++) if (DIM_SECONDS[i] == f) { s.dimAfter = (uint8_t)i; return true; }
  }
  return false;
}

bool applyForm(Settings &s, const char *form) {
  Settings draft = s;
  bool any = false;
  for (const char *p = form; *p;) {
    const char *end = strchr(p, '&');
    if (!end) end = p + strlen(p);
    const char *eq = (const char *)memchr(p, '=', end - p);
    char k[10], v[16];
    if (!eq || !decode(p, eq, k, sizeof k) || !decode(eq + 1, end, v, sizeof v) || !applyOne(draft, k, v)) return false;
    any = true;
    p = *end ? end + 1 : end;
  }
  if (!any) return false;
  draft.sanitize();
  s = draft;
  return true;
}

bool jsonString(const char *t, char *out, size_t n) {
  size_t k = 0;
  auto add = [&](const char *a) { while (*a) { if (k + 1 >= n) return false; out[k++] = *a++; } return true; };
  bool ok = add("\"");
  for (; ok && *t; t++) {
    const unsigned char c = (unsigned char)*t;
    char b[8] = {(char)c, 0};
    if (c == '"' || c == '\\') { b[0] = '\\'; b[1] = (char)c; b[2] = 0; }
    else if (c < 32) snprintf(b, sizeof b, "\\u%04x", c);
    ok = add(b);
  }
  ok = ok && add("\"");
  if (n) out[ok ? k : 0] = 0;
  return ok;
}

size_t stateJson(const Settings &s, const Live &l, char *out, size_t n) {
  static const char *STATUS[] = {"startup", "off", "idle", "wait", "wait", "heating", "cooling", "fault", "limit"};
  static const char *MODE[] = {"off", "heat", "cool"};
  char temp[12] = "null", hum[12] = "null", ssid[200] = "\"\"", rtemp[12] = "null";
  if (l.tempValid && l.tempC > -60 && l.tempC < 150) {
    snprintf(temp, sizeof temp, "%.2f", l.tempC);
    if (l.humidity >= 0 && l.humidity <= 100) snprintf(hum, sizeof hum, "%d", (int)lroundf(l.humidity));
  }
  if (l.net) jsonString(l.net->ssid, ssid, sizeof ssid);
  const RoomInfo &r = l.room;
  if (r.paired && r.heard && !r.fault && r.tempC > -60 && r.tempC < 150) snprintf(rtemp, sizeof rtemp, "%.2f", r.tempC);
  auto tf = [](bool b) { return b ? "true" : "false"; };
  const int len = snprintf(out, n,
    "{\"status\":\"%s\",\"wait\":%lu,\"temp\":%s,\"hum\":%s,\"mode\":\"%s\",\"fan\":\"%s\","
    "\"heat\":%.3f,\"cool\":%.3f,\"min\":%.1f,\"max\":%.1f,\"unit\":\"%s\","
    "\"bright\":%d,\"idle\":%d,\"dim\":%d,\"offset\":%.1f,\"knob\":\"%s\","
    "\"y\":%s,\"wob\":%s,\"g\":%s,\"relays\":%s,\"bench\":%s,\"sim\":%s,"
    "\"uptime\":%lu,\"version\":\"%s\",\"ssid\":%s,\"rssi\":%d,"
    "\"src\":\"%s\",\"from\":\"%s\",\"roomLost\":%s,\"ownLost\":%s,"
    "\"room\":{\"paired\":%s,\"pairing\":%s,\"heard\":%s,\"fault\":%s,\"temp\":%s,\"age\":%lu,\"rssi\":%d}}",
    STATUS[(int)l.status], (unsigned long)l.waitS, temp, hum, MODE[(int)s.mode], s.fan == FanMode::On ? "on" : "auto",
    s.heatC, s.coolC, TARGET_MIN_C, TARGET_MAX_C, s.fahrenheit ? "F" : "C",
    s.bright, s.idle, DIM_SECONDS[s.dimAfter], s.offset * 0.1f, s.knobReverse ? "reversed" : "normal",
    tf(l.relays.comp), tf(l.relays.valve), tf(l.relays.fan), tf(l.relaysEnabled), tf(l.bench), tf(l.simulated),
    (unsigned long)l.uptimeS, l.version, ssid, l.net ? l.net->rssi : 0,
    SOURCES[(int)s.source], SOURCES[(int)l.used], tf(l.roomLost), tf(l.ownLost),
    tf(r.paired), tf(r.pairing), tf(r.heard), tf(r.fault), rtemp, (unsigned long)r.ageS, r.rssi);
  return len > 0 && (size_t)len < n ? (size_t)len : 0;
}
