/*
 * config.h - Compile-time configuration of the Lighting Switch Panel.
 *
 * Board pins are in board_sc01plus.h. Everything that differs between DEPLOYED UNITS (WiFi, MQTT,
 * switch list, display...) is runtime configuration, stored in NVS and edited from the web UI.
 */
#pragma once
#include <Arduino.h>

#if !defined(CONFIG_IDF_TARGET_ESP32S3)
  #error "Select an ESP32-S3 board: Tools > Board > esp32 > ESP32S3 Dev Module"
#endif

#define FW_NAME     "SC01Plus-SwitchPanel"
#define FW_VERSION  "1.0.0"

// ---- Network ----
#define MAX_WIFI_NETS          5
#define AP_DEFAULT_PASSWORD    "12345678"                // WPA2 needs >= 8 characters
#define AP_ACTIVE_WINDOW_MS    (5UL * 60UL * 1000UL)     // AP stays up 5 min after boot
#define AP_RETURN_AFTER_MS     60000UL                   // ...and returns after 60 s without WiFi
#define STA_CONNECT_TIMEOUT_MS 15000UL                   // per network
#define STA_RETRY_PAUSE_MS     10000UL                   // after every known network failed
#define STA_RETRY_PAUSE_AP_MS  60000UL                   // same, while somebody is on the AP
#define HTTP_PORT              80

// ---- MQTT ----
#define MQTT_DEFAULT_PORT      1883
#define MQTT_RECONNECT_MS      5000
// A controller heartbeat carries 32 relay names (up to 24 characters each, more bytes in UTF-8).
// PubSubClient silently drops anything larger than this buffer.
#define MQTT_BUFFER_SIZE       8192

// ---- Switches ----
#define MAX_SWITCHES           32     // entries in the switch list (shown + hidden)
#define MAX_DEVICES            48     // controllers / Tasmota devices tracked
#define MAX_RELAYS             32     // relays per device
#define RELAYS_PER_MODULE      8
#define LABEL_MAX_CHARS        24     // same limit as the relay controller's names
#define DEVICE_ID_MAX          64
#define DEVICE_OFFLINE_MS      35000  // no heartbeat for this long = offline (portal: OFFLINE_AFTER_S)
#define CONFIRM_TIMEOUT_MS     10000  // no confirmation after a tap (same as the portal)
#define FAIL_SHOW_MS           5000   // how long a tile says "No response"

// ---- Time ----
#define TIME_SYNC_THRESHOLD_S  5
#define TIME_VALID_EPOCH       1704067200                // 2024-01-01: anything before = not set
#define DEFAULT_TIME_TOPIC     "server_data/timeSync"    // the portal's server time broadcast
#define DEFAULT_TZ             "UTC0"

// ---- Users / sessions (auth.cpp is shared with the relay controller) ----
#define MAX_USERS              8
#define MAX_SESSIONS           8
#define SESSION_TTL_MS         (30UL * 60UL * 1000UL)
#define DEFAULT_ADMIN_USER     "admin"
#define DEFAULT_ADMIN_PASS     "admin"

// Factory reset: keep a finger on the screen while powering up, for this long.
// (The relay controller's BOOT button method cannot be used: GPIO0 is an LCD signal here.)
#define FACTORY_RESET_HOLD_MS  10000
