/*
 * settings.h - Runtime configuration + persistence (NVS via Preferences.h).
 *
 * NVS namespaces:
 *   "cfg"    network, MQTT, identity, time
 *   "disp"   display settings
 *   "sw"     switch list (see switches.cpp)
 *   "users"  user table (auth.cpp)
 *
 * g_cfg is written only at boot. The web UI saves a modified COPY and reboots, so other tasks can
 * read g_cfg without locking. Display settings are plain integers and are applied at once.
 */
#pragma once
#include <Arduino.h>
#include "config.h"

struct WifiNet { String ssid, pass; };

struct DeviceSettings {
  String deviceId, deviceName, location;
  WifiNet wifi[MAX_WIFI_NETS];            // empty ssid = unused slot
  bool   staticIp;                        // applies to wifi[0] only; the others always use DHCP
  String ipAddr, ipMask, ipGateway, ipDns1, ipDns2;
  String apPass;
  bool   apAutoOff;
  bool     mqttEnabled;
  String   mqttHost;
  uint16_t mqttPort;
  String   mqttUser, mqttPass;
  String tz, timeTopic, ntpServer;
};

struct DisplaySettings {
  uint8_t  cols, rows;      // tiles per page: 2-4 x 2-3
  uint8_t  brightness;      // 10-100 %
  uint8_t  dimLevel;        // brightness when idle: 0 = blank (default), else % of normal
  uint16_t dimAfterS;       // idle time before that; 0 = never
  bool     flip;            // rotate 180 degrees
};

extern DeviceSettings  g_cfg;
extern DisplaySettings g_disp;
extern String g_macStr;                       // "AABBCCDDEEFF"

void   settingsBegin();
void   settingsSave(const DeviceSettings& c);
void   displaySave(const DisplaySettings& d); // also applies it (g_disp)
void   settingsFactoryReset();
String defaultDeviceId();                     // "panel-" + last 6 hex digits of the MAC
String sanitizeDeviceId(const String& in);    // [a-z0-9-], max 32 chars
