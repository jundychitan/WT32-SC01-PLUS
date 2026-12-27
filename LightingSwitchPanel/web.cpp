/*
 * web.cpp - HTTP server: JSON API and embedded pages. Same conventions as the relay controller:
 * POST bodies are form-encoded, responses are JSON, saved passwords are never sent to the browser.
 *
 *  Public       GET /login   POST /api/login   POST /api/logout
 *  Any user     GET /   GET /api/state   POST /api/switch (i, state=on|off)   POST /api/time   POST /api/password
 *  Admin only   GET/POST /api/switches (data=<JSON list>)   GET /api/devices   POST /api/display   (applied at once)
 *               GET/POST /api/config (saves + reboots)      GET/POST /api/wifi/scan
 *               GET/POST /api/users   POST /api/users/delete   POST /api/users/reset
 *               POST /api/reboot   POST /api/factory-reset
 */
#include "web.h"
#include "auth.h"
#include "config.h"
#include "logo.h"
#include "mqtt.h"
#include "settings.h"
#include "switches.h"
#include "timekeeping.h"
#include "web_pages.h"
#include "wifi_net.h"
#include <ArduinoJson.h>
#include <ESPAsyncWebServer.h>

static AsyncWebServer server(HTTP_PORT);
static volatile uint32_t s_rebootAt = 0;
static volatile bool     s_factoryReset = false;

// ---------------------------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------------------------
static String param(AsyncWebServerRequest* r, const char* name) {
  if (r->hasParam(name, true))  return r->getParam(name, true)->value();
  if (r->hasParam(name, false)) return r->getParam(name, false)->value();
  return String();
}

static String sessionToken(AsyncWebServerRequest* r) {
  if (!r->hasHeader("Cookie")) return String();
  String c = r->header("Cookie");
  int i = c.indexOf("SID=");
  if (i < 0) return String();
  int e = c.indexOf(';', i);
  return c.substring(i + 4, e < 0 ? c.length() : e);
}

static void sendJson(AsyncWebServerRequest* r, int code, const String& body) {
  AsyncWebServerResponse* resp = r->beginResponse(code, "application/json", body);
  resp->addHeader("Cache-Control", "no-store");
  r->send(resp);
}

static void sendOk(AsyncWebServerRequest* r)                   { sendJson(r, 200, "{\"ok\":true}"); }
static void sendErr(AsyncWebServerRequest* r, int code, const String& msg) {
  String m = msg;
  m.replace("\"", "'");
  sendJson(r, code, "{\"ok\":false,\"error\":\"" + m + "\"}");
}

// Returns true if the caller has at least `need`. Otherwise sends 401/403 and returns false.
static bool requireRole(AsyncWebServerRequest* r, Role need, SessionInfo* out = nullptr) {
  SessionInfo s = authCheck(sessionToken(r));
  if (s.role == Role::None) { sendErr(r, 401, "login required"); return false; }
  if ((uint8_t)s.role < (uint8_t)need) { sendErr(r, 403, "admin rights required"); return false; }
  if (out) *out = s;
  return true;
}

static void scheduleReboot(uint32_t inMs) { s_rebootAt = millis() + inMs; if (!s_rebootAt) s_rebootAt = 1; }

static void handleState(AsyncWebServerRequest* r) {
  SessionInfo s;
  if (!requireRole(r, Role::User, &s)) return;
  JsonDocument d;
  d["id"]         = g_cfg.deviceId;
  d["name"]       = g_cfg.deviceName;
  d["location"]   = g_cfg.location;
  d["mac"]        = g_macStr;
  d["fw"]         = FW_VERSION;
  d["time"]       = timeLocalString();
  d["timeValid"]  = timeIsValid();
  d["uptime"]     = (uint32_t)(millis() / 1000);
  d["ssid"]       = networkSsid();
  d["rssi"]       = networkRssi();
  d["ip"]         = networkStaIp();
  d["ap"]         = networkApActive();
  d["mqtt"]       = mqttConnected();
  d["mqttEn"]     = g_cfg.mqttEnabled;
  d["mqttStatus"] = mqttStatusText();
  d["user"]       = s.user;
  d["role"]       = s.role == Role::Admin ? "admin" : "user";
  d["rev"]        = switchesRevision();
  String sw = switchesStateJson();
  d["switches"]   = serialized(sw);
  String out;
  serializeJson(d, out);
  sendJson(r, 200, out);
}

static void handleSwitch(AsyncWebServerRequest* r) {
  if (!requireRole(r, Role::User)) return;
  String st = param(r, "state"), i = param(r, "i");
  if ((st != "on" && st != "off") || i.isEmpty()) return sendErr(r, 400, "i and state=on|off are required");
  if ((uint32_t)param(r, "rev").toInt() != switchesRevision()) return sendErr(r, 409, "the switch list has changed, try again");
  String why = switchesSet(i.toInt(), st == "on");
  why.isEmpty() ? sendOk(r) : sendErr(r, 409, "Not switched: " + why);
}

static void handleTime(AsyncWebServerRequest* r) {
  if (!requireRole(r, Role::User)) return;
  int64_t epoch = atoll(param(r, "epoch").c_str());
  int res = timeSyncFromEpoch(epoch, "web");
  sendJson(r, res < 0 ? 400 : 200,
           String("{\"ok\":") + (res >= 0 ? "true" : "false") + ",\"result\":\"" +
           (res > 0 ? "updated" : res == 0 ? "unchanged" : "rejected") + "\",\"time\":\"" + timeLocalString() + "\"}");
}

// Validate static IP settings. Returns "" if fine, else a message for the user.
static uint32_t ipU32(const IPAddress& a) { return ((uint32_t)a[0] << 24) | (a[1] << 16) | (a[2] << 8) | a[3]; }
static String checkStaticIp(const String& sIp, const String& sMask, const String& sGw,
                            const String& sD1, const String& sD2) {
  IPAddress ip, mask, gw, d;
  if (!ip.fromString(sIp))     return "IP address is not valid (e.g. 192.168.1.50)";
  if (!mask.fromString(sMask)) return "subnet mask is not valid (e.g. 255.255.255.0)";
  if (!gw.fromString(sGw))     return "gateway is not valid (e.g. 192.168.1.1)";
  if (sD1.length() && !d.fromString(sD1)) return "DNS 1 is not valid";
  if (sD2.length() && !d.fromString(sD2)) return "DNS 2 is not valid";
  uint32_t i = ipU32(ip), m = ipU32(mask), g = ipU32(gw), inv = ~m;
  if (m == 0 || (inv & (inv + 1)) != 0 || inv < 3) return "subnet mask is not valid (e.g. 255.255.255.0)";
  if ((i & m) != (g & m)) return "the gateway is not in the same subnet as the IP address";
  if ((i & inv) == 0 || (i & inv) == inv) return "the IP address is the network or broadcast address of the subnet";
  if ((g & inv) == 0 || (g & inv) == inv) return "the gateway is the network or broadcast address of the subnet";
  if (i == g) return "the IP address and the gateway must be different";
  if ((i >> 24) == 0 || (i >> 24) == 127 || (i >> 24) >= 224) return "the IP address is not usable";
  return "";
}

static void handleGetConfig(AsyncWebServerRequest* r) {
  if (!requireRole(r, Role::Admin)) return;
  JsonDocument d;
  d["deviceId"]   = g_cfg.deviceId;
  d["deviceName"] = g_cfg.deviceName;
  d["location"]   = g_cfg.location;
  d["defaultId"]  = defaultDeviceId();
  d["maxWifi"]    = MAX_WIFI_NETS;
  JsonArray nets = d["wifi"].to<JsonArray>();
  for (auto& n : g_cfg.wifi) {
    if (n.ssid.isEmpty()) continue;
    JsonObject o = nets.add<JsonObject>();
    o["ssid"] = n.ssid;
    o["set"]  = n.pass.length() > 0;            // passwords are never sent back
  }
  d["apAutoOff"]  = g_cfg.apAutoOff;
  d["ipMode"]     = g_cfg.staticIp ? "static" : "dhcp";
  d["ipAddr"]     = g_cfg.ipAddr;
  d["ipMask"]     = g_cfg.ipMask;
  d["ipGw"]       = g_cfg.ipGateway;
  d["ipDns1"]     = g_cfg.ipDns1;
  d["ipDns2"]     = g_cfg.ipDns2;
  String cur = networkIpJson();
  d["ipCur"]      = serialized(cur);
  d["mqttEn"]     = g_cfg.mqttEnabled;
  d["mqttHost"]   = g_cfg.mqttHost;
  d["mqttPort"]   = g_cfg.mqttPort;
  d["mqttUser"]   = g_cfg.mqttUser;
  d["mqttPassSet"] = g_cfg.mqttPass.length() > 0;
  d["tz"]         = g_cfg.tz;
  d["ntp"]        = g_cfg.ntpServer;
  d["timeTopic"]  = g_cfg.timeTopic;
  JsonObject s = d["disp"].to<JsonObject>();
  s["cols"] = g_disp.cols;  s["rows"] = g_disp.rows;  s["bri"] = g_disp.brightness;
  s["dim"]  = g_disp.dimLevel;  s["dimS"] = g_disp.dimAfterS;  s["flip"] = g_disp.flip ? 1 : 0;
  String out;
  serializeJson(d, out);
  sendJson(r, 200, out);
}

static bool textOk(const String& s, size_t maxLen) {
  if (s.length() > maxLen) return false;
  for (size_t i = 0; i < s.length(); i++) if ((unsigned char)s[i] < ' ') return false;
  return true;
}

// wifi = JSON [{"ssid","pass","open"}], in order of preference for hidden networks. An empty password keeps
// the one saved for the same SSID. Returns "" if fine, else a message for the user.
static String parseWifi(const String& json, DeviceSettings& c) {
  JsonDocument j;
  if (deserializeJson(j, json) || !j.is<JsonArray>()) return "the WiFi list is not valid";
  if (j.size() > MAX_WIFI_NETS) return "at most " + String(MAX_WIFI_NETS) + " WiFi networks";
  WifiNet nets[MAX_WIFI_NETS];
  int n = 0;
  for (JsonVariantConst o : j.as<JsonArrayConst>()) {
    String ssid = o["ssid"] | "", pass = o["pass"] | "";
    if (ssid.isEmpty() || !textOk(ssid, 32)) return "WiFi network " + String(n + 1) + ": the name must be 1-32 characters";
    for (int k = 0; k < n; k++) if (nets[k].ssid == ssid) return "WiFi network '" + ssid + "' is listed twice";
    if (o["open"] | false) pass = "";
    else if (pass.isEmpty()) {
      for (auto& old : g_cfg.wifi) if (old.ssid == ssid) pass = old.pass;
      if (pass.isEmpty()) return "enter the password of '" + ssid + "', or tick Open";
    } else if (pass.length() < 8 || !textOk(pass, 63)) return "the password of '" + ssid + "' must be 8-63 characters";
    nets[n].ssid = ssid;
    nets[n++].pass = pass;
  }
  for (int i = 0; i < MAX_WIFI_NETS; i++) c.wifi[i] = nets[i];
  return "";
}

// Everything is checked on a copy. Nothing is stored unless all of it is valid.
static void handlePostConfig(AsyncWebServerRequest* r) {
  if (!requireRole(r, Role::Admin)) return;
  DeviceSettings c = g_cfg;
  c.deviceId   = sanitizeDeviceId(param(r, "deviceId"));
  c.deviceName = param(r, "deviceName");
  c.location   = param(r, "location");
  c.deviceName.trim();
  c.location.trim();
  if (!textOk(c.deviceName, 48) || !textOk(c.location, 64)) return sendErr(r, 400, "name or location is too long");

  String e = parseWifi(param(r, "wifi"), c);
  if (e.length()) return sendErr(r, 400, e);
  String apPass = param(r, "apPass");
  if (apPass.length()) {
    if (apPass.length() < 8 || !textOk(apPass, 63)) return sendErr(r, 400, "AP password must be 8-63 characters");
    c.apPass = apPass;
  }
  c.apAutoOff = param(r, "apAutoOff") == "1";

  c.staticIp = param(r, "ipMode") == "static";
  if (c.staticIp) {
    if (c.wifi[0].ssid.isEmpty()) return sendErr(r, 400, "Static IP: add a WiFi network first");
    c.ipAddr = param(r, "ipAddr");  c.ipMask = param(r, "ipMask");  c.ipGateway = param(r, "ipGw");
    c.ipDns1 = param(r, "ipDns1");  c.ipDns2 = param(r, "ipDns2");
    for (String* s : {&c.ipAddr, &c.ipMask, &c.ipGateway, &c.ipDns1, &c.ipDns2}) s->trim();
    e = checkStaticIp(c.ipAddr, c.ipMask, c.ipGateway, c.ipDns1, c.ipDns2);
    if (e.length()) return sendErr(r, 400, "Static IP: " + e);
  }

  // Broker: accept "mqtt://host:1883/", "tcp://host" or "host:port" and keep just the host.
  int port = param(r, "mqttPort").toInt();
  String host = param(r, "mqttHost");
  host.trim();
  if (host.startsWith("mqtts://") || host.startsWith("wss://")) return sendErr(r, 400, "TLS brokers are not supported");
  int sch = host.indexOf("://");
  if (sch >= 0) host = host.substring(sch + 3);
  int slash = host.indexOf('/');
  if (slash >= 0) host = host.substring(0, slash);
  int colon = host.lastIndexOf(':');
  if (colon > 0 && host.indexOf(':') == colon) {
    port = host.substring(colon + 1).toInt();
    host = host.substring(0, colon);
  }
  if (port < 1 || port > 65535) return sendErr(r, 400, "MQTT port must be 1-65535");
  if (!textOk(host, 253) || host.indexOf(' ') >= 0) return sendErr(r, 400, "invalid MQTT broker host");
  c.mqttEnabled = param(r, "mqttEn") == "1";
  if (c.mqttEnabled && host.isEmpty()) return sendErr(r, 400, "MQTT is enabled: enter the broker host");
  c.mqttHost = host;
  c.mqttPort = port;
  c.mqttUser = param(r, "mqttUser");
  if (param(r, "mqttPass").length()) c.mqttPass = param(r, "mqttPass");
  if (param(r, "clearMqttPass") == "1") c.mqttPass = "";
  if (!textOk(c.mqttUser, 128) || !textOk(c.mqttPass, 128)) return sendErr(r, 400, "MQTT username or password is too long");

  c.tz = param(r, "tz").length() ? param(r, "tz") : String(DEFAULT_TZ);
  c.ntpServer = param(r, "ntp");
  c.timeTopic = param(r, "timeTopic");
  c.ntpServer.trim();
  c.timeTopic.trim();
  if (!textOk(c.tz, 64) || !textOk(c.ntpServer, 128) || !textOk(c.timeTopic, 128)) return sendErr(r, 400, "a time setting is too long");
  if (c.timeTopic.indexOf('#') >= 0 || c.timeTopic.indexOf('+') >= 0) return sendErr(r, 400, "the time topic cannot contain # or +");

  settingsSave(c);
  Serial.println("[WEB] configuration saved, rebooting");
  sendJson(r, 200, "{\"ok\":true,\"deviceId\":\"" + c.deviceId + "\"}");
  scheduleReboot(1500);
}

static void handleDisplay(AsyncWebServerRequest* r) {
  if (!requireRole(r, Role::Admin)) return;
  int cols = param(r, "cols").toInt(), rows = param(r, "rows").toInt(), bri = param(r, "bri").toInt(),
      dim = param(r, "dim").toInt(), dimS = param(r, "dimS").toInt();
  if (cols < 2 || cols > 4 || rows < 2 || rows > 3) return sendErr(r, 400, "layout must be 2-4 columns and 2-3 rows");
  if (bri < 10 || bri > 100) return sendErr(r, 400, "brightness must be 10-100 %");
  if (dim < 0 || dim > 100)  return sendErr(r, 400, "dimmed brightness must be 0-100 %");
  if (dimS != 0 && (dimS < 5 || dimS > 3600)) return sendErr(r, 400, "dim after must be 5-3600 s, or 0 for never");
  DisplaySettings d;
  d.cols = cols; d.rows = rows; d.brightness = bri; d.dimLevel = dim; d.dimAfterS = dimS;
  d.flip = param(r, "flip") == "1";
  displaySave(d);
  sendOk(r);
}

static void handleUsersPost(AsyncWebServerRequest* r) {
  if (!requireRole(r, Role::Admin)) return;
  String err;
  Role role = param(r, "role") == "admin" ? Role::Admin : Role::User;
  authUpsertUser(param(r, "user"), param(r, "pass"), role, err) ? sendOk(r) : sendErr(r, 400, err);
}

static void handleUsersReset(AsyncWebServerRequest* r) {
  SessionInfo s;
  if (!requireRole(r, Role::Admin, &s)) return;
  String temp, err;
  if (!authResetPassword(param(r, "user"), s.user, temp, err)) return sendErr(r, 400, err);
  sendJson(r, 200, "{\"ok\":true,\"tempPass\":\"" + temp + "\"}");   // alphabet needs no escaping
}

static void handleUsersDelete(AsyncWebServerRequest* r) {
  SessionInfo s;
  if (!requireRole(r, Role::Admin, &s)) return;
  String err;
  authDeleteUser(param(r, "user"), s.user, err) ? sendOk(r) : sendErr(r, 400, err);
}

static void handlePassword(AsyncWebServerRequest* r) {
  SessionInfo s;
  if (!requireRole(r, Role::User, &s)) return;
  String err;
  if (r->hasParam("confirm", true) && param(r, "confirm") != param(r, "new"))
    return sendErr(r, 400, "the new passwords don't match");
  authChangeOwnPassword(s.user, param(r, "old"), param(r, "new"), err) ? sendOk(r) : sendErr(r, 400, err);
}

static void handleLogin(AsyncWebServerRequest* r) {
  String token = authLogin(param(r, "user"), param(r, "pass"), r->client()->remoteIP().toString());
  if (token.isEmpty()) return sendErr(r, 401, "invalid credentials (or too many attempts - wait 30 s)");
  AsyncWebServerResponse* resp = r->beginResponse(200, "application/json", "{\"ok\":true}");
  resp->addHeader("Set-Cookie", "SID=" + token + "; Path=/; HttpOnly; SameSite=Strict");
  resp->addHeader("Cache-Control", "no-store");
  r->send(resp);
}

static void handleLogout(AsyncWebServerRequest* r) {
  authLogout(sessionToken(r));
  AsyncWebServerResponse* resp = r->beginResponse(200, "application/json", "{\"ok\":true}");
  resp->addHeader("Set-Cookie", "SID=; Path=/; Max-Age=0; HttpOnly; SameSite=Strict");
  r->send(resp);
}

// Streams a buffer straight from flash without copying it to the heap. This "filler" form of
// beginResponse exists in both the legacy me-no-dev ESPAsyncWebServer 1.2.x and ESP32Async 3.x.
static void sendFlash(AsyncWebServerRequest* r, const char* type, const uint8_t* data, size_t len,
                      const char* cache) {
  AsyncWebServerResponse* resp = r->beginResponse(String(type), len,
      [data, len](uint8_t* buf, size_t maxLen, size_t index) -> size_t {
        size_t n = len - index;
        if (n > maxLen) n = maxLen;
        memcpy(buf, data + index, n);
        return n;
      });
  resp->addHeader("Cache-Control", cache);
  r->send(resp);
}

static void sendPage(AsyncWebServerRequest* r, const char* page) {
  sendFlash(r, "text/html", (const uint8_t*)page, strlen(page), "no-store");
}

// ---------------------------------------------------------------------------------------------
typedef void (*Handler)(AsyncWebServerRequest*);
static void onRole(const char* path, WebRequestMethodComposite method, Role role, Handler fn) {
  server.on(path, method, [role, fn](AsyncWebServerRequest* r) { if (requireRole(r, role)) fn(r); });
}

void webBegin() {
  server.on("/login", HTTP_GET, [](AsyncWebServerRequest* r) { sendPage(r, LOGIN_HTML); });
  server.on("/logo.png", HTTP_GET, [](AsyncWebServerRequest* r) {
    sendFlash(r, "image/png", LOGO_PNG, sizeof(LOGO_PNG), "public, max-age=86400");
  });
  server.on("/", HTTP_GET, [](AsyncWebServerRequest* r) {
    if (authCheck(sessionToken(r)).role == Role::None) { r->redirect("/login"); return; }
    sendPage(r, APP_HTML);
  });
  server.on("/api/login",    HTTP_POST, handleLogin);
  server.on("/api/logout",   HTTP_POST, handleLogout);
  server.on("/api/state",    HTTP_GET,  handleState);
  // Exact paths come first where one path is the start of another ("/api/users" matches "/api/users/x").
  onRole("/api/switches", HTTP_GET,  Role::Admin, [](AsyncWebServerRequest* r) { sendJson(r, 200, switchesListJson()); });
  onRole("/api/switches", HTTP_POST, Role::Admin, [](AsyncWebServerRequest* r) {
    String err;
    switchesFromJson(param(r, "data"), err) ? sendOk(r) : sendErr(r, 400, err);
  });
  server.on("/api/switch",   HTTP_POST, handleSwitch);
  onRole("/api/devices",  HTTP_GET,  Role::Admin, [](AsyncWebServerRequest* r) { sendJson(r, 200, switchesDevicesJson()); });
  server.on("/api/display",  HTTP_POST, handleDisplay);
  server.on("/api/time",     HTTP_POST, handleTime);
  server.on("/api/password", HTTP_POST, handlePassword);
  server.on("/api/config",   HTTP_GET,  handleGetConfig);
  server.on("/api/config",   HTTP_POST, handlePostConfig);
  onRole("/api/wifi/scan", HTTP_GET,  Role::Admin, [](AsyncWebServerRequest* r) { sendJson(r, 200, networkScanJson()); });
  onRole("/api/wifi/scan", HTTP_POST, Role::Admin, [](AsyncWebServerRequest* r) { networkRequestScan(); sendOk(r); });
  server.on("/api/users/delete", HTTP_POST, handleUsersDelete);
  server.on("/api/users/reset",  HTTP_POST, handleUsersReset);
  onRole("/api/users", HTTP_GET, Role::Admin, [](AsyncWebServerRequest* r) { sendJson(r, 200, authUsersJson()); });
  server.on("/api/users", HTTP_POST, handleUsersPost);
  onRole("/api/reboot", HTTP_POST, Role::Admin, [](AsyncWebServerRequest* r) { sendOk(r); scheduleReboot(1000); });
  onRole("/api/factory-reset", HTTP_POST, Role::Admin, [](AsyncWebServerRequest* r) {
    sendOk(r);
    s_factoryReset = true;
    scheduleReboot(1000);
  });
  server.onNotFound([](AsyncWebServerRequest* r) { r->send(404, "text/plain", "Not found"); });
  server.begin();
  Serial.printf("[WEB] server listening on port %d\n", HTTP_PORT);
}

void webLoop() {
  if (!s_rebootAt || (int32_t)(millis() - s_rebootAt) < 0) return;
  if (s_factoryReset) {
    Serial.println("[WEB] FACTORY RESET");
    settingsFactoryReset();
  }
  delay(100);
  ESP.restart();
}
