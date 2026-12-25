#include "wifi_link.h"
#include <Arduino.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <WiFi.h>
#include "esp_http_server.h"
#include "lwip/sockets.h"
#include "qrcode.h"
#include "web_pages.h"

namespace {

constexpr const char *HOST = "thermostat";                       // -> http://thermostat.local
constexpr const char *AP_NAME = "Thermostat-setup";
const IPAddress AP_IP(192, 168, 4, 1);

constexpr uint32_t SETUP_MS = 10UL * 60 * 1000;                  // setup closes by itself
constexpr uint32_t JOIN_MS = 25000;
constexpr uint32_t AFTER_JOIN_MS = 20000;                        // lets the phone read the result
constexpr uint32_t RETRY_MS = 60000;

// True once `ms` have passed since `since`. Times stamped a moment after `now` count as 0 ms, not as 49 days.
bool passed(uint32_t now, uint32_t since, uint32_t ms) { return (int32_t)(now - since) > (int32_t)ms; }
constexpr size_t FORM_MAX = 256;

NetInfo net;
char savedSsid[33] = "", savedPass[65] = "";
char joinSsid[33] = "", joinPass[65] = "";
bool apUp = false, scanning = false, mdnsUp = false;
uint32_t setupAt = 0, joinAt = 0, joinedAt = 0, retryAt = 0, rssiAt = 0;
volatile uint8_t lastReason = 0;
const char *joinError = "";
DNSServer dns;
httpd_handle_t server = nullptr;

// ---- shared between the main loop and the web server task, protected by `lock`
SemaphoreHandle_t lock;
QueueHandle_t forms;
Settings snapSettings;
Live snapLive;
NetInfo snapNet;
char networks[1400] = "[]";
bool joinAsked = false, scanAsked = false;
uint32_t formsTaken = 0, formsShown = 0;

struct Guard {
  Guard() { xSemaphoreTake(lock, portMAX_DELAY); }
  ~Guard() { xSemaphoreGive(lock); }
};

// ---------------------------------------------------------------- web server (runs in its own task)

// True if the phone is on the thermostat's own setup network
bool viaSetup(httpd_req_t *r) {
  sockaddr_in6 a = {};
  socklen_t n = sizeof a;
  if (getsockname(httpd_req_to_sockfd(r), (sockaddr *)&a, &n) != 0) return false;
  const uint32_t ip = a.sin6_family == AF_INET ? ((sockaddr_in *)&a)->sin_addr.s_addr : a.sin6_addr.un.u32_addr[3];
  return ip == (uint32_t)AP_IP;
}

// Another website open on the phone must not be able to control the thermostat:
// the address has to be ours, and changes need a header that other sites cannot send.
bool allowed(httpd_req_t *r, bool change) {
  char host[48] = "", ip[16], mark[4];
  if (httpd_req_get_hdr_value_str(r, "Host", host, sizeof host) != ESP_OK) return false;
  if (char *colon = strchr(host, ':')) *colon = 0;
  { Guard g; strlcpy(ip, snapNet.ip, sizeof ip); }
  const bool ours = !strcasecmp(host, "thermostat.local") || !strcasecmp(host, HOST) || (ip[0] && !strcmp(host, ip)) ||
                    (viaSetup(r) && !strcmp(host, "192.168.4.1"));
  return ours && (!change || httpd_req_get_hdr_value_str(r, "X-Thermostat", mark, sizeof mark) == ESP_OK);
}

esp_err_t fail(httpd_req_t *r, const char *status) {
  httpd_resp_set_status(r, status);
  httpd_resp_set_type(r, "application/json");
  return httpd_resp_sendstr(r, "{}");
}

esp_err_t sendJson(httpd_req_t *r, const char *json) {
  httpd_resp_set_type(r, "application/json");
  httpd_resp_set_hdr(r, "Cache-Control", "no-store");
  return httpd_resp_sendstr(r, json);
}

bool readBody(httpd_req_t *r, char *out, size_t n) {
  if (r->content_len == 0 || r->content_len >= n) return false;
  size_t got = 0;
  while (got < r->content_len) {
    const int k = httpd_req_recv(r, out + got, r->content_len - got);
    if (k <= 0) return false;
    got += k;
  }
  out[got] = 0;
  return strlen(out) == got;
}

esp_err_t sendState(httpd_req_t *r) {
  static char json[1400];                                        // one request at a time: the server has one task
  size_t n;
  {
    Guard g;
    Live l = snapLive;
    l.net = &snapNet;
    n = stateJson(snapSettings, l, json, sizeof json);
  }
  return n ? sendJson(r, json) : fail(r, "500 Internal Server Error");
}

esp_err_t onPage(httpd_req_t *r) {
  httpd_resp_set_type(r, "text/html; charset=utf-8");
  httpd_resp_set_hdr(r, "Content-Encoding", "gzip");
  httpd_resp_set_hdr(r, "Cache-Control", "no-cache");
  httpd_resp_set_hdr(r, "X-Frame-Options", "DENY");
  if (viaSetup(r)) return httpd_resp_send(r, (const char *)PAGE_SETUP, sizeof PAGE_SETUP);
  return httpd_resp_send(r, (const char *)PAGE_MAIN, sizeof PAGE_MAIN);
}

esp_err_t onIcon(httpd_req_t *r) {
  httpd_resp_set_type(r, "image/png");
  httpd_resp_set_hdr(r, "Cache-Control", "max-age=86400");
  return httpd_resp_send(r, (const char *)PAGE_ICON, sizeof PAGE_ICON);
}

esp_err_t onState(httpd_req_t *r) { return allowed(r, false) ? sendState(r) : fail(r, "403 Forbidden"); }

esp_err_t onSet(httpd_req_t *r) {
  char body[FORM_MAX];
  if (!allowed(r, true)) return fail(r, "403 Forbidden");
  if (!readBody(r, body, sizeof body)) return fail(r, "400 Bad Request");
  uint32_t before;
  {
    Guard g;
    Settings test = snapSettings;
    if (!applyForm(test, body)) before = UINT32_MAX;
    else before = formsTaken;
  }
  if (before == UINT32_MAX) return fail(r, "400 Bad Request");
  if (xQueueSend(forms, body, 0) != pdTRUE) return fail(r, "503 Service Unavailable");
  for (int i = 0; i < 100; i++) {                                // answer with the new state, usually after a few ms
    { Guard g; if (formsShown > before) break; }
    vTaskDelay(pdMS_TO_TICKS(10));
  }
  return sendState(r);
}

esp_err_t onWifiStatus(httpd_req_t *r) {
  static char json[1800];
  static const char *NAMES[] = {"notset", "connecting", "connected", "setup", "joining", "failed"};
  if (!viaSetup(r) || !allowed(r, false)) return fail(r, "403 Forbidden");
  char ssid[200];
  {
    Guard g;
    jsonString(snapNet.ssid, ssid, sizeof ssid);
    snprintf(json, sizeof json, "{\"state\":\"%s\",\"error\":\"%s\",\"ssid\":%s,\"ip\":\"%s\",\"scanning\":%s,\"nets\":%s}",
             NAMES[(int)snapNet.state], joinError, ssid, snapNet.ip, scanning || scanAsked ? "true" : "false", networks);
  }
  return sendJson(r, json);
}

esp_err_t onWifiScan(httpd_req_t *r) {
  if (!viaSetup(r) || !allowed(r, true)) return fail(r, "403 Forbidden");
  { Guard g; scanAsked = true; }
  return sendJson(r, "{}");
}

esp_err_t onWifiJoin(httpd_req_t *r) {
  char body[400], ssid[33], pass[65];
  if (!viaSetup(r) || !allowed(r, true)) return fail(r, "403 Forbidden");
  if (!readBody(r, body, sizeof body) || !formValue(body, "ssid", ssid, sizeof ssid) || !ssid[0] ||
      !formValue(body, "pass", pass, sizeof pass) || (pass[0] && strlen(pass) < 8)) return fail(r, "400 Bad Request");
  {
    Guard g;                                                     // released before answering: a slow phone must not hold up the main loop
    strlcpy(joinSsid, ssid, sizeof joinSsid);
    strlcpy(joinPass, pass, sizeof joinPass);
    joinAsked = true;
  }
  return sendJson(r, "{}");
}

// Phones test a new network with their own addresses. Sending them here opens the setup page by itself.
esp_err_t onOther(httpd_req_t *r, httpd_err_code_t) {
  if (!viaSetup(r)) return fail(r, "404 Not Found");
  httpd_resp_set_status(r, "302 Found");
  httpd_resp_set_hdr(r, "Location", "http://192.168.4.1/");
  httpd_resp_set_hdr(r, "Cache-Control", "no-store");
  return httpd_resp_sendstr(r, "Thermostat setup");
}

void startServer() {
  if (server) return;
  httpd_config_t c = HTTPD_DEFAULT_CONFIG();
  c.stack_size = 7168;
  c.core_id = 0;                                                 // the thermostat itself runs on core 1
  c.lru_purge_enable = true;
  c.recv_wait_timeout = c.send_wait_timeout = 4;
  if (httpd_start(&server, &c) != ESP_OK) { server = nullptr; Serial.println("ERROR: web server did not start"); return; }
  auto on = [](const char *uri, httpd_method_t m, esp_err_t (*fn)(httpd_req_t *)) {
    httpd_uri_t u = {};
    u.uri = uri; u.method = m; u.handler = fn;
    httpd_register_uri_handler(server, &u);
  };
  on("/", HTTP_GET, onPage);
  on("/icon.png", HTTP_GET, onIcon);
  on("/api/state", HTTP_GET, onState);
  on("/api/set", HTTP_POST, onSet);
  on("/api/wifi", HTTP_GET, onWifiStatus);
  on("/api/wifi", HTTP_POST, onWifiJoin);
  on("/api/scan", HTTP_POST, onWifiScan);
  httpd_register_err_handler(server, HTTPD_404_NOT_FOUND, onOther);
}

// ---------------------------------------------------------------- connection (runs in the main loop)

void makeQr(const char *text) {
  net.qr = QrCode();
  esp_qrcode_config_t c = {};
  c.max_qrcode_version = 6;
  c.qrcode_ecc_level = ESP_QRCODE_ECC_MED;
  c.display_func = [](esp_qrcode_handle_t q) {
    const int n = esp_qrcode_get_size(q);
    if (n > QrCode::MAX) return;
    net.qr.size = n;
    for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) if (esp_qrcode_get_module(q, x, y)) net.qr.set(x, y);
  };
  esp_qrcode_generate(&c, text);
}

void makeSetupQr() {
  char t[80];
  snprintf(t, sizeof t, "WIFI:T:WPA;S:%s;P:%s;;", net.apName, net.apPass);
  makeQr(t);
}

void connectSaved(uint32_t now) {
  net.ip[0] = 0;
  net.qr = QrCode();
  strlcpy(net.ssid, savedSsid, sizeof net.ssid);
  retryAt = now;
  if (!savedSsid[0]) { net.state = Net::NotSet; return; }
  net.state = Net::Connecting;
  WiFi.setAutoReconnect(true);
  WiFi.begin(savedSsid, savedPass[0] ? savedPass : nullptr);
}

void onConnected(uint32_t now) {
  net.state = Net::Connected;
  strlcpy(net.ssid, WiFi.SSID().c_str(), sizeof net.ssid);
  strlcpy(net.ip, WiFi.localIP().toString().c_str(), sizeof net.ip);
  net.rssi = WiFi.RSSI();
  rssiAt = now;
  char url[32];
  snprintf(url, sizeof url, "http://%s/", net.ip);
  makeQr(url);
  startServer();
  if (!mdnsUp && (mdnsUp = MDNS.begin(HOST))) MDNS.addService("http", "tcp", 80);
  Serial.printf("Wi-Fi connected: http://%s/ or http://%s.local/\n", net.ip, HOST);
}

void closeAp() {
  if (!apUp) return;
  apUp = false;
  dns.stop();
  WiFi.softAPdisconnect(true);
  Serial.println("Wi-Fi setup closed");
}

void collectScan() {
  const int found = WiFi.scanComplete();
  if (found == WIFI_SCAN_RUNNING) return;
  Guard g;
  scanning = false;
  if (found < 0) return;
  size_t len = 1;
  strcpy(networks, "[");
  for (int i = 0, kept = 0; i < found && kept < 15; i++) {       // strongest first
    const String name = WiFi.SSID(i);
    bool seen = name.isEmpty();
    for (int j = 0; j < i && !seen; j++) seen = WiFi.SSID(j) == name;
    char q[200], row[240];
    if (seen || !jsonString(name.c_str(), q, sizeof q)) continue;
    const int n = snprintf(row, sizeof row, "%s{\"s\":%s,\"r\":%d,\"l\":%d}", kept ? "," : "", q, (int)WiFi.RSSI(i),
                           WiFi.encryptionType(i) != WIFI_AUTH_OPEN);
    if (len + n + 2 > sizeof networks) break;
    memcpy(networks + len, row, n + 1);
    len += n;
    kept++;
  }
  strcpy(networks + len, "]");
  WiFi.scanDelete();
}

void saveNetwork() {
  strlcpy(savedSsid, joinSsid, sizeof savedSsid);
  strlcpy(savedPass, joinPass, sizeof savedPass);
  Preferences p;
  p.begin("wifi", false);
  p.putString("ssid", savedSsid);
  p.putString("pass", savedPass);
  p.end();
}

void tickSetup(uint32_t now) {
  if (scanning) collectScan();
  bool join = false, scan = false;
  {
    Guard g;
    if (joinAsked && !scanning && net.state != Net::Joining) { join = true; joinAsked = false; }
    if (scanAsked && !scanning && net.state != Net::Joining) { scan = scanning = true; scanAsked = false; }
    if (join) { scan = false; scanning = false; joinError = ""; }
  }
  if (scan) WiFi.scanNetworks(true);
  if (join) {
    net.state = Net::Joining;
    strlcpy(net.ssid, joinSsid, sizeof net.ssid);
    joinAt = now;
    lastReason = 0;
    WiFi.setAutoReconnect(true);
    WiFi.begin(joinSsid, joinPass[0] ? joinPass : nullptr);
    Serial.println("Trying the new Wi-Fi network");
  }
  if (net.state == Net::Joining) {
    if (WiFi.status() == WL_CONNECTED) {
      saveNetwork();
      onConnected(now);
      joinedAt = now;
    } else if (passed(now, joinAt, JOIN_MS)) {
      WiFi.setAutoReconnect(false);
      WiFi.disconnect();
      const uint8_t why = lastReason;
      { Guard g; joinError = why == WIFI_REASON_NO_AP_FOUND ? "notfound"
                           : (why == WIFI_REASON_AUTH_FAIL || why == WIFI_REASON_HANDSHAKE_TIMEOUT ||
                              why == WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT || why == WIFI_REASON_AUTH_EXPIRE) ? "password" : "other"; }
      net.state = Net::Failed;
      setupAt = now;
      Serial.printf("Could not join (reason %d)\n", why);
    }
  } else if (passed(now, setupAt, SETUP_MS)) wifi_link::closeSetup(now);
}

}  // namespace

// ---------------------------------------------------------------- public

void wifi_link::begin() {
  lock = xSemaphoreCreateMutex();
  forms = xQueueCreate(4, FORM_MAX);
  Preferences p;
  p.begin("wifi", false);
  p.getString("ssid", savedSsid, sizeof savedSsid);
  p.getString("pass", savedPass, sizeof savedPass);
  p.end();
  WiFi.persistent(false);
  WiFi.setHostname(HOST);
  WiFi.onEvent([](WiFiEvent_t, WiFiEventInfo_t i) { lastReason = i.wifi_sta_disconnected.reason; },
               ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  WiFi.mode(WIFI_STA);                                           // always on: the room sensor needs it too
  connectSaved(millis());                                        // does nothing until a network is saved
}

void wifi_link::openSetup(uint32_t now) {
  if (setupOpen(net.state)) return;
  WiFi.setAutoReconnect(false);
  WiFi.mode(WIFI_AP_STA);
  WiFi.disconnect();
  strlcpy(net.apName, AP_NAME, sizeof net.apName);
  snprintf(net.apPass, sizeof net.apPass, "%08u", (unsigned)(esp_random() % 100000000u));    // new password every time
  WiFi.softAPConfig(AP_IP, AP_IP, IPAddress(255, 255, 255, 0));
  if (!WiFi.softAP(net.apName, net.apPass, 1, 0, 2)) Serial.println("ERROR: setup network did not start");
  apUp = true;
  dns.start();
  startServer();
  net.state = Net::Setup;
  net.ip[0] = net.ssid[0] = 0;
  makeSetupQr();
  setupAt = now;
  { Guard g; joinAsked = false; scanAsked = true; joinError = ""; strcpy(networks, "[]"); }
  Serial.printf("Wi-Fi setup open: join \"%s\", then open http://192.168.4.1/\n", net.apName);
}

void wifi_link::closeSetup(uint32_t now) {
  if (!setupOpen(net.state)) return;
  WiFi.setAutoReconnect(false);
  WiFi.disconnect();
  closeAp();
  WiFi.mode(WIFI_STA);
  { Guard g; scanning = scanAsked = joinAsked = false; }
  connectSaved(now);
}

void wifi_link::tick(uint32_t now) {
  if (setupOpen(net.state)) { tickSetup(now); return; }
  if (apUp && passed(now, joinedAt, AFTER_JOIN_MS)) closeAp();
  if (net.state == Net::NotSet) return;
  const bool up = WiFi.status() == WL_CONNECTED;
  if (up && net.state != Net::Connected) onConnected(now);
  else if (!up && net.state == Net::Connected) {
    Serial.println("Wi-Fi lost, reconnecting");
    net.state = Net::Connecting;
    net.ip[0] = 0;
    retryAt = now;
  } else if (!up && passed(now, retryAt, RETRY_MS)) {                  // the automatic reconnect gave up
    WiFi.disconnect();
    connectSaved(now);
  } else if (up && passed(now, rssiAt, 3000)) {
    rssiAt = now;
    net.rssi = WiFi.RSSI();
    const String ip = WiFi.localIP().toString();
    if (ip != net.ip) onConnected(now);                          // the router gave us a new address
  }
}

const NetInfo &wifi_link::info() { return net; }

bool wifi_link::takeForm(char *out, size_t n) {
  char f[FORM_MAX];
  if (xQueueReceive(forms, f, 0) != pdTRUE) return false;
  strlcpy(out, f, n);
  Guard g;
  formsTaken++;
  return true;
}

void wifi_link::publish(const Settings &s, const Live &l) {
  Guard g;
  snapSettings = s;
  snapLive = l;
  snapNet = net;
  formsShown = formsTaken;
}
