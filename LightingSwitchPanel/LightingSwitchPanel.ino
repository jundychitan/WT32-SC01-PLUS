/*
 * Lighting Switch Panel for the Smart Panlee SC01 Plus (ZX3D50CE08S / WT32-SC01 Plus)
 *
 * A touchscreen switch panel for the relay controllers of modbus_relayV2 (and Tasmota switches). It
 * talks MQTT to the same broker as the controllers and the lighting portal. See ../README.md.
 *
 * Arduino IDE: ESP32S3 Dev Module | USB CDC On Boot: Enabled | Partition Scheme: Huge APP (3MB No OTA)
 * Libraries: LovyanGFX, PubSubClient, ArduinoJson 7, ESP Async WebServer + Async TCP (ESP32Async)
 *
 * Tasks: ui (display + touch) | loop() (WiFi, MQTT) | async_tcp (web server, only stores and queues)
 */
#include "auth.h"
#include "config.h"
#include "mqtt.h"
#include "settings.h"
#include "switches.h"
#include "timekeeping.h"
#include "ui.h"
#include "web.h"
#include "wifi_net.h"

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.printf("\n\n=== %s v%s ===\n", FW_NAME, FW_VERSION);
  settingsBegin();
  Serial.printf("[SYS] MAC %s  ID %s  flash %u MB\n", g_macStr.c_str(), g_cfg.deviceId.c_str(),
                (unsigned)(ESP.getFlashChipSize() >> 20));
  switchesBegin();
  timeBegin();
  networkBegin();
  mqttBegin();
  uiBegin();
  authBegin();
  webBegin();
}

void loop() {
  networkLoop();
  mqttLoop();
  switchesLoop();
  webLoop();
  delay(2);
}
