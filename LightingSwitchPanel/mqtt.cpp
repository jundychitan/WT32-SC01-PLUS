#include "mqtt.h"
#include "config.h"
#include "settings.h"
#include "switches.h"
#include "timekeeping.h"
#include "wifi_net.h"
#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>

static WiFiClient    s_net;
static PubSubClient  s_mqtt(s_net);
static uint32_t      s_lastAttempt = 0;
static volatile bool s_up = false;          // read by other tasks (PubSubClient is not thread-safe)
static volatile int  s_lastState = 0;
static volatile bool s_attempted = false, s_dnsFailed = false;

// {"time":"2026-12-20T16:31:18+08:00"}, optionally prefixed "timeSync = "; or {"epoch":...}; or a bare time
static void onServerTime(const String& p) {
  int64_t epoch = 0;
  bool ok = false;
  int brace = p.indexOf('{');
  if (brace >= 0) {
    JsonDocument d;
    if (!deserializeJson(d, p.c_str() + brace)) {
      if (d["time"].is<const char*>()) ok = timeParseIso(d["time"].as<const char*>(), epoch);
      else if (d["epoch"].is<int64_t>()) { epoch = d["epoch"].as<int64_t>(); ok = true; }
    }
  } else {
    String v = p.substring(p.indexOf('=') + 1);
    v.trim();
    ok = timeParseIso(v.c_str(), epoch);
  }
  if (!ok) { Serial.printf("[TIME] cannot read the time on %s\n", g_cfg.timeTopic.c_str()); return; }
  if (epoch > 100000000000LL) epoch /= 1000;
  timeSyncFromEpoch(epoch, "mqtt server time");
}

static void onMessage(char* topic, uint8_t* payload, unsigned int len) {
  if (g_cfg.timeTopic.length() && g_cfg.timeTopic == topic) {
    if (len < 200) { String p; p.concat((const char*)payload, len); onServerTime(p); }
    return;
  }
  switchesOnMessage(topic, (const char*)payload, len);
}

static void tryConnect() {
  s_attempted = true;
  IPAddress ip;                             // resolve first, so a DNS failure is reported as such
  s_dnsFailed = !ip.fromString(g_cfg.mqttHost) && !WiFi.hostByName(g_cfg.mqttHost.c_str(), ip);
  if (s_dnsFailed) { Serial.printf("[MQTT] cannot resolve '%s'\n", g_cfg.mqttHost.c_str()); return; }
  s_mqtt.setServer(ip, g_cfg.mqttPort);
  String clientId = g_cfg.deviceId + "-" + g_macStr.substring(8);
  String lwt = "panel/" + g_cfg.deviceId + "/LWT";
  bool auth = g_cfg.mqttUser.length();
  if (!s_mqtt.connect(clientId.c_str(), auth ? g_cfg.mqttUser.c_str() : nullptr, auth ? g_cfg.mqttPass.c_str() : nullptr,
                      lwt.c_str(), 1, true, "Offline")) {
    s_lastState = s_mqtt.state();
    Serial.printf("[MQTT] connect to %s:%u failed, state=%d\n", g_cfg.mqttHost.c_str(), g_cfg.mqttPort, (int)s_lastState);
    return;
  }
  Serial.printf("[MQTT] connected as %s\n", clientId.c_str());
  s_up = true;
  switchesMqttUp(true);                     // before subscribing: retained states follow at once
  s_mqtt.publish(lwt.c_str(), "Online", true);
  s_mqtt.subscribe("tele/+/+", 1);
  s_mqtt.subscribe("stat/+/relay/+", 1);
  s_mqtt.subscribe("stat/+/+", 1);
  if (g_cfg.timeTopic.length()) s_mqtt.subscribe(g_cfg.timeTopic.c_str(), 0);
}

void mqttBegin() {
  if (!s_mqtt.setBufferSize(MQTT_BUFFER_SIZE)) Serial.println("[MQTT] not enough memory for the buffer");
  s_mqtt.setKeepAlive(30);
  s_mqtt.setSocketTimeout(3);
  s_mqtt.setCallback(onMessage);
}

void mqttLoop() {
  if (!g_cfg.mqttEnabled || g_cfg.mqttHost.isEmpty()) return;
  if (s_up && (!networkStaConnected() || !s_mqtt.connected())) {
    s_lastState = s_mqtt.state();
    s_mqtt.disconnect();
    s_up = false;
    s_lastAttempt = millis();
    switchesMqttUp(false);
    Serial.println("[MQTT] connection lost");
  }
  if (!networkStaConnected()) return;
  if (!s_up) {
    if (!s_attempted || millis() - s_lastAttempt >= MQTT_RECONNECT_MS) {
      tryConnect();
      s_lastAttempt = millis();
    }
    return;
  }
  SwitchCommand c;
  while (switchesNextCommand(c)) {
    bool ok = s_mqtt.publish(c.topic, c.payload);
    Serial.printf("[MQTT] -> %s : %s%s\n", c.topic, c.payload, ok ? "" : "  (FAILED)");
  }
  s_mqtt.loop();
}

bool mqttConnected() { return s_up; }

String mqttStatusText() {
  const String hp = g_cfg.mqttHost + ":" + String(g_cfg.mqttPort);
  if (!g_cfg.mqttEnabled)       return "disabled - set Enabled to Yes";
  if (g_cfg.mqttHost.isEmpty()) return "no broker host set";
  if (!networkStaConnected())   return "waiting for WiFi - the panel is not connected to your network";
  if (s_up)                     return "connected to " + hp;
  String h = g_cfg.mqttHost;
  h.toLowerCase();
  if (h == "localhost" || h.startsWith("127.") || h == networkStaIp())
    return "'" + g_cfg.mqttHost + "' means this panel itself - enter the broker computer's LAN IP address instead";
  if (!s_attempted)             return "connecting to " + hp + "...";
  if (s_dnsFailed)              return "cannot find host '" + g_cfg.mqttHost + "' - check the name or use the broker's IP address";
  String why;
  switch (s_lastState) {
    case -4: why = "the broker did not answer in time"; break;
    case -3: case -1: why = "the connection was dropped"; break;
    case -2: why = "cannot reach it - wrong IP/port, the broker only listens on localhost "
                   "(Mosquitto 2: add 'listener 1883 0.0.0.0'), or a firewall blocks the port"; break;
    case 1:  why = "the broker does not support MQTT 3.1.1"; break;
    case 2:  why = "the broker rejected the client ID"; break;
    case 3:  why = "the broker is unavailable"; break;
    case 4:  why = "wrong username or password"; break;
    case 5:  why = "not authorized - check the user and the broker's ACL"; break;
    default: why = "error " + String(s_lastState); break;
  }
  return "not connected to " + hp + ": " + why + " (retrying every " + String(MQTT_RECONNECT_MS / 1000) + " s)";
}
