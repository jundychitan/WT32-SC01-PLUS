#include "settings.h"
#include <Preferences.h>
#include <esp_mac.h>

DeviceSettings  g_cfg;
DisplaySettings g_disp;
String g_macStr;

static void computeMac() {
  uint8_t m[6];
  esp_read_mac(m, ESP_MAC_WIFI_STA);
  char buf[13];
  snprintf(buf, sizeof(buf), "%02X%02X%02X%02X%02X%02X", m[0], m[1], m[2], m[3], m[4], m[5]);
  g_macStr = buf;
}

String defaultDeviceId() {
  String s = "panel-" + g_macStr.substring(6);
  s.toLowerCase();
  return s;
}

String sanitizeDeviceId(const String& in) {
  String out;
  for (size_t i = 0; i < in.length() && out.length() < 32; i++) {
    char c = tolower(in[i]);
    if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-') out += c;
    else if (c == '_' || c == ' ' || c == '.') out += '-';
  }
  while (out.startsWith("-")) out.remove(0, 1);
  while (out.endsWith("-"))   out.remove(out.length() - 1);
  return out.isEmpty() ? defaultDeviceId() : out;
}

static void loadCfg() {
  Preferences p;
  p.begin("cfg", true);
  g_cfg.deviceId   = sanitizeDeviceId(p.getString("devId", defaultDeviceId()));
  g_cfg.deviceName = p.getString("devName", "Lighting Panel");
  g_cfg.location   = p.getString("loc", "Unassigned");
  for (int i = 0; i < MAX_WIFI_NETS; i++) {
    char k[8];
    snprintf(k, sizeof(k), "w%ds", i); g_cfg.wifi[i].ssid = p.getString(k, "");
    snprintf(k, sizeof(k), "w%dp", i); g_cfg.wifi[i].pass = p.getString(k, "");
  }
  g_cfg.staticIp    = p.getBool("ipSt", false);
  g_cfg.ipAddr      = p.getString("ipAd", "");
  g_cfg.ipMask      = p.getString("ipMk", "255.255.255.0");
  g_cfg.ipGateway   = p.getString("ipGw", "");
  g_cfg.ipDns1      = p.getString("ipD1", "");
  g_cfg.ipDns2      = p.getString("ipD2", "");
  g_cfg.apPass      = p.getString("apPass", AP_DEFAULT_PASSWORD);
  g_cfg.apAutoOff   = p.getBool("apOff", true);
  g_cfg.mqttEnabled = p.getBool("mqEn", false);
  g_cfg.mqttHost    = p.getString("mqHost", "");
  g_cfg.mqttPort    = p.getUShort("mqPort", MQTT_DEFAULT_PORT);
  g_cfg.mqttUser    = p.getString("mqUser", "");
  g_cfg.mqttPass    = p.getString("mqPass", "");
  g_cfg.tz          = p.getString("tz", DEFAULT_TZ);
  g_cfg.ntpServer   = p.getString("ntp", "");
  g_cfg.timeTopic   = p.isKey("tmTopic") ? p.getString("tmTopic", "") : String(DEFAULT_TIME_TOPIC);
  p.end();
  if (g_cfg.apPass.length() < 8 || g_cfg.apPass.length() > 63) g_cfg.apPass = AP_DEFAULT_PASSWORD;
  if (!g_cfg.mqttPort) g_cfg.mqttPort = MQTT_DEFAULT_PORT;
}

void settingsSave(const DeviceSettings& c) {
  Preferences p;
  p.begin("cfg", false);
  p.putString("devId",   c.deviceId);
  p.putString("devName", c.deviceName);
  p.putString("loc",     c.location);
  for (int i = 0; i < MAX_WIFI_NETS; i++) {
    char k[8];
    snprintf(k, sizeof(k), "w%ds", i); p.putString(k, c.wifi[i].ssid);
    snprintf(k, sizeof(k), "w%dp", i); p.putString(k, c.wifi[i].pass);
  }
  p.putBool  ("ipSt",    c.staticIp);
  p.putString("ipAd",    c.ipAddr);
  p.putString("ipMk",    c.ipMask);
  p.putString("ipGw",    c.ipGateway);
  p.putString("ipD1",    c.ipDns1);
  p.putString("ipD2",    c.ipDns2);
  p.putString("apPass",  c.apPass);
  p.putBool  ("apOff",   c.apAutoOff);
  p.putBool  ("mqEn",    c.mqttEnabled);
  p.putString("mqHost",  c.mqttHost);
  p.putUShort("mqPort",  c.mqttPort);
  p.putString("mqUser",  c.mqttUser);
  p.putString("mqPass",  c.mqttPass);
  p.putString("tz",      c.tz);
  p.putString("ntp",     c.ntpServer);
  p.putString("tmTopic", c.timeTopic);
  p.end();
}

static DisplaySettings cleanDisplay(DisplaySettings d) {
  d.cols = constrain(d.cols, 2, 4);
  d.rows = constrain(d.rows, 2, 3);
  d.brightness = constrain(d.brightness, 10, 100);
  if (d.dimLevel > 100) d.dimLevel = 100;
  return d;
}

static void loadDisplay() {
  Preferences p;
  p.begin("disp", true);
  DisplaySettings d;
  d.cols       = p.getUChar("cols", 3);
  d.rows       = p.getUChar("rows", 2);
  d.brightness = p.getUChar("bri", 80);
  d.dimLevel   = p.getUChar("dim", 0);       // blank...
  d.dimAfterS  = p.getUShort("dimS", 60);    // ...after 1 minute
  d.flip       = p.getBool("flip", false);
  p.end();
  g_disp = cleanDisplay(d);
}

void displaySave(const DisplaySettings& in) {
  DisplaySettings d = cleanDisplay(in);
  Preferences p;
  p.begin("disp", false);
  p.putUChar ("cols", d.cols);
  p.putUChar ("rows", d.rows);
  p.putUChar ("bri",  d.brightness);
  p.putUChar ("dim",  d.dimLevel);
  p.putUShort("dimS", d.dimAfterS);
  p.putBool  ("flip", d.flip);
  p.end();
  g_disp = d;
}

void settingsFactoryReset() {
  for (auto ns : {"cfg", "disp", "sw", "users"}) {
    Preferences p;
    p.begin(ns, false);
    p.clear();
    p.end();
  }
}

void settingsBegin() {
  computeMac();
  loadCfg();
  loadDisplay();
}
