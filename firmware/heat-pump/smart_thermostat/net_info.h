// net_info.h — what the screen and the web page know about the Wi-Fi connection.
#pragma once
#include <stdint.h>

enum class Net : uint8_t { NotSet, Connecting, Connected, Setup, Joining, Failed };   // the last three: setup is open
inline bool setupOpen(Net n) { return n >= Net::Setup; }

struct QrCode {
  static constexpr int MAX = 41;                 // version 6
  uint8_t size = 0;                              // 0 = no code
  uint8_t bits[(MAX * MAX + 7) / 8] = {};
  bool get(int x, int y) const { const int i = y * size + x; return bits[i >> 3] >> (i & 7) & 1; }
  void set(int x, int y) { const int i = y * size + x; bits[i >> 3] |= 1 << (i & 7); }
};

struct NetInfo {
  Net    state = Net::NotSet;
  char   ssid[33] = "";
  char   ip[16] = "";
  int    rssi = 0;
  char   apName[20] = "", apPass[12] = "";       // the thermostat's own setup network
  QrCode qr;                                     // setup: joins that network. Connected: opens the page
};
