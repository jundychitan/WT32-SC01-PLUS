#include "wifi_net.h"
#include "config.h"
#include "settings.h"
#include <WiFi.h>
#include <ESPmDNS.h>
#include <ArduinoJson.h>

enum class Sta : uint8_t { Idle, Scanning, Connecting };
static Sta      s_sta = Sta::Idle;
static uint32_t s_staSince = 0;                 // when the current state began
static uint32_t s_pause = 0;                    // Idle: wait this long before the next round
static int8_t   s_try[MAX_WIFI_NETS];           // networks to try this round, best first
static int      s_tryCount = 0, s_tryNext = 0;

static bool     s_apActive = false, s_mdnsUp = false, s_wasConnected = false;
static uint32_t s_lostAt = 0;

static volatile bool     s_scanWanted = false;  // asked for by the web UI
static const char* volatile s_scanState = "idle";
static String            s_scanResult = "[]";
static SemaphoreHandle_t s_scanLock = nullptr;
#define SCAN_TIMEOUT_MS  15000
#define SCAN_MAX_RESULTS 30

bool   networkStaConnected() { return WiFi.status() == WL_CONNECTED; }
bool   networkApActive()     { return s_apActive; }
String networkStaIp()        { return networkStaConnected() ? WiFi.localIP().toString() : String(""); }
String networkSsid()         { return networkStaConnected() ? WiFi.SSID() : String(""); }
int    networkRssi()         { return networkStaConnected() ? WiFi.RSSI() : 0; }
bool   networkConfigured() {
  for (auto& n : g_cfg.wifi) if (n.ssid.length()) return true;
  return false;
}

static void startAp() {
  if (s_apActive) return;
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(g_macStr.c_str(), g_cfg.apPass.c_str());
  s_apActive = true;
  Serial.printf("[WIFI] AP '%s' up at %s\n", g_macStr.c_str(), WiFi.softAPIP().toString().c_str());
}

static void stopAp() {
  if (!s_apActive) return;
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  s_apActive = false;
  Serial.println("[WIFI] AP off (station connected, AP auto-off enabled)");
}

static void startMdns() {
  if (s_mdnsUp) MDNS.end();
  s_mdnsUp = MDNS.begin(g_cfg.deviceId.c_str());
  if (!s_mdnsUp) { Serial.println("[MDNS] failed to start"); return; }
  MDNS.addService("http", "tcp", HTTP_PORT);
  MDNS.addServiceTxt("http", "tcp", "location", g_cfg.location.c_str());
  MDNS.addServiceTxt("http", "tcp", "mac", g_macStr.c_str());
  MDNS.addServiceTxt("http", "tcp", "fw", FW_VERSION);
}

// ---- station ----------------------------------------------------------------------------------
static void applyIpConfig(int i) {
  IPAddress ip, mask, gw, d1, d2, none(0, 0, 0, 0);
  if (i == 0 && g_cfg.staticIp && ip.fromString(g_cfg.ipAddr) && mask.fromString(g_cfg.ipMask) &&
      gw.fromString(g_cfg.ipGateway)) {
    if (!d1.fromString(g_cfg.ipDns1)) d1 = gw;
    if (!d2.fromString(g_cfg.ipDns2)) d2 = none;
    WiFi.config(ip, gw, mask, d1, d2);
  } else {
    WiFi.config(none, none, none);              // back to DHCP
  }
}

static void idle(uint32_t pause) { s_sta = Sta::Idle; s_staSince = millis(); s_pause = pause; }

static void tryNextNetwork() {
  if (s_tryNext >= s_tryCount) {
    // Every attempt retunes the radio and disturbs a phone on our AP, so go slower while one is there.
    idle(s_apActive && WiFi.softAPgetStationNum() > 0 ? STA_RETRY_PAUSE_AP_MS : STA_RETRY_PAUSE_MS);
    return;
  }
  int i = s_try[s_tryNext++];
  WiFi.disconnect(false, false);
  applyIpConfig(i);
  const WifiNet& n = g_cfg.wifi[i];
  Serial.printf("[WIFI] connecting to '%s'...\n", n.ssid.c_str());
  WiFi.begin(n.ssid.c_str(), n.pass.length() ? n.pass.c_str() : nullptr);
  s_sta = Sta::Connecting;
  s_staSince = millis();
}

static void startScan() {
  if (!networkStaConnected()) WiFi.disconnect(false, false);   // the driver won't scan while connecting
  WiFi.scanDelete();
  s_sta = Sta::Scanning;
  s_staSince = millis();
  s_scanState = "scanning";
  s_scanWanted = false;
  WiFi.scanNetworks(true /*async*/, false);
}

// Publish the scan for the web UI and work out which known networks to try, strongest first.
static void useScan(int found) {
  struct Net { String ssid; int rssi, ch; bool open; };
  static Net nets[SCAN_MAX_RESULTS];
  int count = 0;
  for (int i = 0; i < found; i++) {
    String ssid = WiFi.SSID(i);
    if (ssid.isEmpty()) continue;
    int k = 0;
    while (k < count && nets[k].ssid != ssid) k++;
    if (k == count) {
      if (count >= SCAN_MAX_RESULTS) continue;
      nets[count++] = {ssid, WiFi.RSSI(i), WiFi.channel(i), WiFi.encryptionType(i) == WIFI_AUTH_OPEN};
    } else if (WiFi.RSSI(i) > nets[k].rssi) { nets[k].rssi = WiFi.RSSI(i); nets[k].ch = WiFi.channel(i); }
  }
  for (int i = 1; i < count; i++)
    for (int j = i; j > 0 && nets[j].rssi > nets[j - 1].rssi; j--) std::swap(nets[j], nets[j - 1]);

  JsonDocument doc;
  JsonArray arr = doc.to<JsonArray>();
  bool used[MAX_WIFI_NETS] = {};
  s_tryCount = s_tryNext = 0;
  for (int i = 0; i < count; i++) {
    JsonObject o = arr.add<JsonObject>();
    o["ssid"] = nets[i].ssid;  o["rssi"] = nets[i].rssi;
    o["ch"]   = nets[i].ch;    o["open"] = nets[i].open;
    for (int w = 0; w < MAX_WIFI_NETS; w++)
      if (!used[w] && g_cfg.wifi[w].ssid == nets[i].ssid) { used[w] = true; s_try[s_tryCount++] = w; }
  }
  for (int w = 0; w < MAX_WIFI_NETS; w++)          // not seen: hidden, or just missed by the scan
    if (!used[w] && g_cfg.wifi[w].ssid.length()) s_try[s_tryCount++] = w;
  String out;
  serializeJson(doc, out);
  xSemaphoreTake(s_scanLock, portMAX_DELAY);
  s_scanResult = out;
  xSemaphoreGive(s_scanLock);
}

static void staLoop(bool connected, uint32_t now) {
  if (s_sta == Sta::Scanning) {
    int n = WiFi.scanComplete();
    if (n == WIFI_SCAN_RUNNING && now - s_staSince < SCAN_TIMEOUT_MS) return;
    s_scanState = n >= 0 ? "done" : "failed";
    if (n >= 0) useScan(n);
    else useScan(0);                                // still try the known networks, in list order
    WiFi.scanDelete();
    if (connected) idle(0); else tryNextNetwork();
    return;
  }
  if (s_scanWanted) { startScan(); return; }
  if (connected) { if (s_sta == Sta::Connecting) idle(0); return; }
  if (s_sta == Sta::Connecting) {
    if (now - s_staSince > STA_CONNECT_TIMEOUT_MS) { Serial.println("[WIFI] no connection"); tryNextNetwork(); }
    return;
  }
  if (networkConfigured() && now - s_staSince >= s_pause) startScan();
}

void networkRequestScan() { s_scanState = "scanning"; s_scanWanted = true; }

String networkScanJson() {
  xSemaphoreTake(s_scanLock, portMAX_DELAY);
  String nets = s_scanResult;
  xSemaphoreGive(s_scanLock);
  return String("{\"state\":\"") + s_scanState + "\",\"networks\":" + nets + "}";
}

void networkBegin() {
  s_scanLock = xSemaphoreCreateMutex();
  WiFi.persistent(false);                           // credentials live in our own NVS namespace
  WiFi.setAutoReconnect(false);                     // staLoop() decides which network comes next
  WiFi.setHostname(g_cfg.deviceId.c_str());
  WiFi.mode(WIFI_AP_STA);
  WiFi.setSleep(false);
  startAp();
  startMdns();
  if (!networkConfigured()) Serial.println("[WIFI] no known networks - configure via the AP");
}

void networkLoop() {
  uint32_t now = millis();
  bool connected = networkStaConnected();
  if (connected && !s_wasConnected) {
    Serial.printf("[WIFI] connected to '%s', IP %s, RSSI %d\n", WiFi.SSID().c_str(),
                  WiFi.localIP().toString().c_str(), WiFi.RSSI());
    startMdns();                                    // announce on the new interface
  } else if (!connected && s_wasConnected) {
    Serial.println("[WIFI] connection lost");
    s_lostAt = now;
    if (s_sta == Sta::Idle) idle(1000);
  }
  s_wasConnected = connected;
  staLoop(connected, now);

  if (connected && g_cfg.apAutoOff && now > AP_ACTIVE_WINDOW_MS) stopAp();
  else if (!connected && !s_apActive && now - s_lostAt > AP_RETURN_AFTER_MS) startAp();
}

String networkIpJson() {
  bool c = networkStaConnected();
  auto q = [&](IPAddress a) { return c && a != IPAddress(0, 0, 0, 0) ? a.toString() : String(""); };
  JsonDocument d;
  d["mode"] = g_cfg.staticIp && c && WiFi.SSID() == g_cfg.wifi[0].ssid ? "static" : "dhcp";
  d["ssid"] = networkSsid();
  d["ip"]   = q(WiFi.localIP());
  d["mask"] = q(WiFi.subnetMask());
  d["gw"]   = q(WiFi.gatewayIP());
  d["dns1"] = q(WiFi.dnsIP(0));
  d["dns2"] = q(WiFi.dnsIP(1));
  String out;
  serializeJson(d, out);
  return out;
}
