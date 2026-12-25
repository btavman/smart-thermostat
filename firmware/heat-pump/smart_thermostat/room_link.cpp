#include "room_link.h"
#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include "esp_now.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "room_proto.h"

namespace {

constexpr uint32_t PAIR_MS = 2UL * 60 * 1000;

// ---- shared with the receive callback (Wi-Fi task): only touch inside portENTER_CRITICAL(&mux)
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
bool paired = false, pairing = false;
uint8_t peerMac[6], key[room::KEY_LEN];
bool askSeen = false;
uint8_t askMac[6];
uint32_t asksHeard = 0;                                                // for the log
bool heard = false, fresh = false, fault = false;
int16_t centiC = 0;
uint16_t battMv = 0;
int rssi = 0;
int64_t heardAt = 0;                                                   // µs, 64-bit: millis() would make an old reading look new after weeks
uint32_t lastSeq = 0;

// ---- main loop only
uint32_t pairUntil = 0;
volatile int sendResult = -1;

struct Lock {
  Lock() { portENTER_CRITICAL(&mux); }
  ~Lock() { portEXIT_CRITICAL(&mux); }
};

void onSent(const esp_now_send_info_t *, esp_now_send_status_t s) { sendResult = s == ESP_NOW_SEND_SUCCESS ? 0 : 1; }

void onReceive(const esp_now_recv_info_t *info, const uint8_t *data, int len) {
  if (len < 6) return;
  uint32_t magic;
  memcpy(&magic, data, 4);
  if (magic != room::MAGIC || data[5] != room::VERSION) return;

  if (data[4] == room::PAIR_ASK && len == (int)sizeof(room::PairAsk)) {
    Lock l;
    asksHeard++;
    if (pairing && !askSeen) { memcpy(askMac, info->src_addr, 6); askSeen = true; }
    return;
  }
  if (data[4] != room::READING || len != (int)sizeof(room::Reading)) return;

  room::Reading r;
  memcpy(&r, data, sizeof r);
  uint8_t k[room::KEY_LEN];
  {
    Lock l;
    if (!paired || memcmp(info->src_addr, peerMac, 6) != 0) return;     // not our sensor
    memcpy(k, key, sizeof k);
  }
  if (!room::signedBy(k, r)) return;                                   // forged or damaged
  Lock l;
  if (heard && r.seq <= lastSeq) return;                               // an old message played back
  lastSeq = r.seq;
  heard = fresh = true;
  heardAt = esp_timer_get_time();
  fault = r.centiC == room::NO_READING;
  centiC = r.centiC;
  battMv = r.battMv;
  rssi = info->rx_ctrl ? info->rx_ctrl->rssi : 0;
}

void addPeer(const uint8_t *mac) {
  esp_now_peer_info_t p = {};
  memcpy(p.peer_addr, mac, 6);
  p.channel = 0;                                                       // the channel the radio is on now
  p.ifidx = WIFI_IF_STA;
  if (esp_now_is_peer_exist(mac)) esp_now_mod_peer(&p); else esp_now_add_peer(&p);
}

// A sensor asked to pair: send it a new key and keep it if its radio confirms
void answerPairing() {
  uint8_t mac[6];
  {
    Lock l;
    if (!askSeen) return;
    memcpy(mac, askMac, 6);
    askSeen = false;
  }
  room::PairOk ok;
  esp_fill_random(ok.key, sizeof ok.key);
  addPeer(mac);
  sendResult = -1;
  if (esp_now_send(mac, (const uint8_t *)&ok, sizeof ok) == ESP_OK) {
    const uint32_t t0 = millis();
    while (sendResult < 0 && millis() - t0 < 60) delay(1);
  }
  esp_now_del_peer(mac);
  Serial.printf("Room sensor %02X:%02X:%02X:%02X:%02X:%02X asked to pair. Key sent: %s\n", mac[0], mac[1], mac[2], mac[3],
                mac[4], mac[5], sendResult == 0 ? "received" : "NOT received, waiting for it to ask again");
  if (sendResult != 0) return;                                         // it will ask again on its next round

  Preferences p;
  p.begin("room", false);
  p.putBytes("mac", mac, 6);
  p.putBytes("key", ok.key, sizeof ok.key);
  p.end();
  {
    Lock l;
    memcpy(peerMac, mac, 6);
    memcpy(key, ok.key, sizeof key);
    paired = true;
    pairing = heard = fault = false;
  }
  Serial.printf("Room sensor paired: %02X:%02X:%02X:%02X:%02X:%02X\n", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
}

}  // namespace

void room_link::begin() {
  Preferences p;
  p.begin("room", true);
  const bool ok = p.getBytes("mac", peerMac, 6) == 6 && p.getBytes("key", key, sizeof key) == sizeof key;
  p.end();
  paired = ok;
  WiFi.setSleep(false);                                                // keep listening: a sleeping radio misses messages
  if (esp_now_init() != ESP_OK) { Serial.println("ERROR: ESP-NOW did not start"); return; }
  esp_now_register_send_cb(onSent);
  esp_now_register_recv_cb(onReceive);
  Serial.printf("Room sensor: %s\n", ok ? "paired" : "not paired");
}

void room_link::tick(uint32_t now) {
  bool isPairing;
  static uint32_t asksLogged = 0;
  uint32_t asks;
  { Lock l; isPairing = pairing; asks = asksHeard; }
  if (asks != asksLogged && !isPairing) Serial.println("Room sensor pairing request heard, but pairing is not on");
  asksLogged = asks;
  if (isPairing) {
    if ((int32_t)(now - pairUntil) >= 0) { stopPairing(); Serial.println("Room sensor pairing timed out"); }
    else answerPairing();
  }
  bool news;
  float c;
  bool bad;
  int r;
  {
    Lock l;
    news = fresh;
    fresh = false;
    c = centiC / 100.0f;
    bad = fault;
    r = rssi;
  }
  if (news) {
    if (bad) Serial.printf("Room sensor: no reading from its chip (signal %d dBm)\n", r);
    else Serial.printf("Room sensor: %.2f C (signal %d dBm)\n", c, r);
  }
}

void room_link::startPairing(uint32_t now) {
  pairUntil = now + PAIR_MS;
  {
    Lock l;                                                            // never print inside a Lock
    pairing = true;
    askSeen = false;
  }
  Serial.printf("Room sensor pairing on for 2 min. This thermostat is %s, listening on channel %d\n",
                WiFi.macAddress().c_str(), WiFi.channel());
}

void room_link::stopPairing() {
  Lock l;
  pairing = askSeen = false;
}

RoomInfo room_link::info(uint32_t now) {
  RoomInfo i;
  Lock l;
  i.paired = paired;
  i.pairing = pairing;
  i.pairLeftS = pairing && (int32_t)(pairUntil - now) > 0 ? (uint16_t)((pairUntil - now + 999) / 1000) : 0;
  i.heard = heard;
  i.fault = fault;
  i.tempC = centiC / 100.0f;
  i.ageS = heard ? (uint32_t)((esp_timer_get_time() - heardAt) / 1000000) : 0;
  i.rssi = rssi;
  i.battMv = battMv;
  return i;
}
