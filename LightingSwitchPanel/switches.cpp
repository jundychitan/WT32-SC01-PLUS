#include "switches.h"
#include <ArduinoJson.h>
#include <Preferences.h>
#include <vector>

struct Device {
  String   id, name, location;
  DevType  type = DevType::Unknown;
  int8_t   lwt = -1;                // -1 not received, 0 Offline, 1 Online
  bool     alive = false;           // heartbeat received since the broker connection came up
  uint32_t lastBeat = 0;
  uint32_t known = 0, on = 0;       // bit 0 = relay 1
  uint8_t  modOnline = 0xFF, modEn = 0xFF;
  bool     plainPower = false;      // Tasmota: reports "POWER", not "POWER1"
  std::vector<String> relayNames;
};

struct Switch {
  DevType type;
  String  dev;
  uint8_t relay;                    // 1..32
  String  label;
  bool    visible;
  // run time
  bool     pending = false, target = false, failed = false;
  uint32_t since = 0;
};

static std::vector<Device> s_dev;
static std::vector<Switch> s_sw;
static uint32_t            s_rev = 1;
static bool                s_mqttUp = false;
static SemaphoreHandle_t   s_lock = nullptr;
static QueueHandle_t       s_cmds = nullptr;

struct Guard {
  Guard()  { xSemaphoreTake(s_lock, portMAX_DELAY); }
  ~Guard() { xSemaphoreGive(s_lock); }
};

// ---- devices ---------------------------------------------------------------------------------
static bool validDeviceId(const String& s) {       // one MQTT topic level, no wildcards or spaces
  if (s.isEmpty() || s.length() > DEVICE_ID_MAX) return false;
  for (size_t i = 0; i < s.length(); i++) {
    unsigned char c = s[i];
    if (c <= ' ' || c == '/' || c == '#' || c == '+' || c == 0x7F) return false;
  }
  return true;
}

static Device* findDevice(const String& id) {
  for (auto& d : s_dev) if (d.id == id) return &d;
  return nullptr;
}

static bool inList(const String& id) {
  for (auto& w : s_sw) if (w.dev == id) return true;
  return false;
}

static bool deviceOnline(const Device& d) {
  if (!s_mqttUp || d.lwt == 0) return false;
  if (d.type == DevType::Tasmota) return d.lwt == 1;
  // Heartbeats are not retained, so one received on this connection is a real sign of life.
  return d.alive && millis() - d.lastBeat < DEVICE_OFFLINE_MS;
}

static Device* getDevice(const String& id) {
  if (Device* d = findDevice(id)) return d;
  if (!validDeviceId(id)) return nullptr;
  if (s_dev.size() >= MAX_DEVICES) {               // full: forget an offline device nobody uses
    size_t i = 0;
    while (i < s_dev.size() && (inList(s_dev[i].id) || deviceOnline(s_dev[i]))) i++;
    if (i == s_dev.size()) return nullptr;
    s_dev.erase(s_dev.begin() + i);
  }
  s_dev.emplace_back();
  s_dev.back().id = id;
  return &s_dev.back();
}

static void queueCommand(const String& topic, const char* payload) {
  SwitchCommand c;
  strlcpy(c.topic, topic.c_str(), sizeof(c.topic));
  strlcpy(c.payload, payload, sizeof(c.payload));
  xQueueSend(s_cmds, &c, 0);
}

// An empty TelePeriod makes a Tasmota device publish its STATE now (as the web portal does).
static void queryTasmota(const Device& d) { queueCommand("cmnd/" + d.id + "/TelePeriod", ""); }

static void setRelay(Device& d, int relay, bool on) {
  uint32_t bit = 1UL << (relay - 1);
  d.known |= bit;
  if (on) d.on |= bit; else d.on &= ~bit;
  for (auto& w : s_sw)
    if (w.relay == relay && w.dev == d.id && (w.pending || w.failed) && w.target == on) w.pending = w.failed = false;
}

// ---- incoming messages -----------------------------------------------------------------------
static bool parseOnOff(const char* s, bool& on) {
  if (!strcmp(s, "ON"))  { on = true;  return true; }
  if (!strcmp(s, "OFF")) { on = false; return true; }
  return false;
}

// "POWER" or "POWER<1..32>" -> relay number, 0 = something else
static int powerIndex(const char* k, bool& plain) {
  if (strncmp(k, "POWER", 5)) return 0;
  k += 5;
  plain = !*k;
  if (plain) return 1;
  int n = 0;
  for (; *k; k++) { if (!isdigit((unsigned char)*k) || n > 9) return 0; n = n * 10 + (*k - '0'); }
  return n >= 1 && n <= MAX_RELAYS ? n : 0;
}

static void onHeartbeat(const String& id, const char* p, size_t len) {
  JsonDocument filter;
  for (auto k : {"name", "location", "relays", "names", "modules", "modEn"}) filter[k] = true;
  JsonDocument j;
  if (deserializeJson(j, p, len, DeserializationOption::Filter(filter)) || !j["relays"].is<uint32_t>()) return;
  Device* d = getDevice(id);
  if (!d) return;
  d->type = DevType::Modbus;
  d->alive = true;
  d->lastBeat = millis();
  if (d->lwt == 0) d->lwt = 1;
  d->name = j["name"] | "";
  d->location = j["location"] | "";
  auto mask = [](JsonArrayConst a) {
    uint8_t m = 0xFF, i = 0;
    for (JsonVariantConst v : a) { if (i < 8 && !v.as<bool>()) m &= ~(1 << i); i++; }
    return m;
  };
  d->modOnline = mask(j["modules"]);
  d->modEn = mask(j["modEn"]);
  d->relayNames.clear();
  for (JsonVariantConst v : j["names"].as<JsonArrayConst>())
    if (d->relayNames.size() < MAX_RELAYS) d->relayNames.push_back(v | "");
  uint32_t m = j["relays"];
  for (int n = 1; n <= MAX_RELAYS; n++) setRelay(*d, n, m >> (n - 1) & 1);
}

static void onTasmotaJson(const String& id, const char* p, size_t len, bool enroll) {
  JsonDocument j;
  if (deserializeJson(j, p, len) || !j.is<JsonObject>()) return;
  Device* d = findDevice(id);
  for (JsonPairConst kv : j.as<JsonObjectConst>()) {
    bool plain, on;
    int n = powerIndex(kv.key().c_str(), plain);
    if (!n || !kv.value().is<const char*>() || !parseOnOff(kv.value().as<const char*>(), on)) continue;
    if (!d) d = enroll ? getDevice(id) : nullptr;
    if (!d || d->type == DevType::Modbus) return;
    d->type = DevType::Tasmota;
    if (n == 1) d->plainPower = plain;
    if (d->lwt < 0) d->lwt = 1;
    setRelay(*d, n, on);
  }
}

void switchesOnMessage(const char* topic, const char* payload, size_t len) {
  String t(topic);
  int a = t.indexOf('/'), b = t.indexOf('/', a + 1);
  if (a < 0 || b < 0) return;
  String kind = t.substring(0, a), id = t.substring(a + 1, b), leaf = t.substring(b + 1);
  char small[12] = "";                               // ON / OFF / Online / Offline
  if (len < sizeof(small)) { memcpy(small, payload, len); small[len] = 0; }
  Guard g;
  if (kind == "tele") {
    if (leaf == "heartbeat") onHeartbeat(id, payload, len);
    else if (leaf == "STATE") onTasmotaJson(id, payload, len, true);
    else if (leaf == "LWT") {
      int8_t v = !strcmp(small, "Online") ? 1 : !strcmp(small, "Offline") ? 0 : -1;
      Device* d = v < 0 ? nullptr : getDevice(id);
      if (!d) return;
      d->lwt = v;
      if (v == 0) d->alive = false;
      if (v == 1 && d->type == DevType::Tasmota) queryTasmota(*d);
    }
  } else if (kind == "stat") {
    bool on, plain;
    if (leaf.startsWith("relay/")) {
      int n = leaf.substring(6).toInt();
      Device* d = n >= 1 && n <= MAX_RELAYS && parseOnOff(small, on) ? getDevice(id) : nullptr;
      if (d && d->type != DevType::Tasmota) setRelay(*d, n, on);
    } else if (leaf == "RESULT") {
      onTasmotaJson(id, payload, len, true);
    } else if (int n = powerIndex(leaf.c_str(), plain)) {
      Device* d = findDevice(id);
      if (d && d->type == DevType::Tasmota && parseOnOff(small, on)) setRelay(*d, n, on);
    }
  }
}

void switchesMqttUp(bool up) {
  Guard g;
  s_mqttUp = up;
  if (!up) xQueueReset(s_cmds);                      // never deliver an old tap after an outage
  for (auto& d : s_dev) {
    d.alive = false;
    if (!up) d.lwt = -1;                             // retained LWT arrives again on reconnect
    else if (d.type == DevType::Tasmota && inList(d.id)) queryTasmota(d);
  }
  if (!up) for (auto& w : s_sw) if (w.pending) { w.pending = false; w.failed = true; w.since = millis(); }
}

void switchesLoop() {
  Guard g;
  uint32_t now = millis();
  for (auto& w : s_sw) {
    if (w.pending && now - w.since > CONFIRM_TIMEOUT_MS) {
      w.pending = false; w.failed = true; w.since = now;
      Serial.printf("[SW] no confirmation from %s relay %u\n", w.dev.c_str(), w.relay);
    } else if (w.failed && now - w.since > FAIL_SHOW_MS) w.failed = false;
  }
}

bool switchesNextCommand(SwitchCommand& out) { return xQueueReceive(s_cmds, &out, 0) == pdTRUE; }

// ---- views and taps --------------------------------------------------------------------------
static String unavailable(const Switch& w, const Device* d) {
  if (!s_mqttUp) return "No broker";
  if (!d || d->type == DevType::Unknown) return "Not found";
  if (d->type != w.type) return "Wrong type";
  if (!deviceOnline(*d)) return "Offline";
  if (w.type == DevType::Modbus) {
    uint8_t m = 1 << ((w.relay - 1) / RELAYS_PER_MODULE);
    if (!(d->modEn & m)) return "Not installed";
    if (!(d->modOnline & m)) return "Board offline";
  }
  if (!(d->known >> (w.relay - 1) & 1)) return "Waiting";
  return "";
}

static void makeView(const Switch& w, SwitchView& v) {
  const Device* d = findDevice(w.dev);
  uint8_t i = w.relay - 1;
  v.label = w.label;
  if (v.label.isEmpty() && d && i < d->relayNames.size()) v.label = d->relayNames[i];
  if (v.label.isEmpty()) v.label = "Relay " + String(w.relay);
  v.device  = d && d->name.length() ? d->name : w.dev;
  v.why     = unavailable(w, d);
  v.known   = d && (d->known >> i & 1);
  v.on      = v.known && (d->on >> i & 1);
  v.pending = w.pending;
  v.failed  = w.failed;
}

static Switch* visibleAt(int idx) {
  for (auto& w : s_sw) if (w.visible && idx-- == 0) return &w;
  return nullptr;
}

uint32_t switchesRevision() { Guard g; return s_rev; }

int switchesVisibleCount() {
  Guard g;
  int n = 0;
  for (auto& w : s_sw) n += w.visible;
  return n;
}

bool switchesView(int idx, SwitchView& out) {
  Guard g;
  Switch* w = visibleAt(idx);
  if (w) makeView(*w, out);
  return w != nullptr;
}

static String command(Switch& w, bool on) {
  if (w.pending) return "Please wait";
  Device* d = findDevice(w.dev);
  String why = unavailable(w, d);
  if (why.length()) return why;
  if (!uxQueueSpacesAvailable(s_cmds)) return "Busy, try again";
  String t = "cmnd/" + w.dev + "/";
  if (w.type == DevType::Modbus)               t += "relay/" + String(w.relay);
  else if (w.relay == 1 && d->plainPower)      t += "POWER";
  else                                         t += "POWER" + String(w.relay);
  // Always ON or OFF, never TOGGLE: a repeated or late message cannot invert the result.
  queueCommand(t, on ? "ON" : "OFF");
  w.failed = false;
  if ((bool)(d->on >> (w.relay - 1) & 1) != on) { w.pending = true; w.target = on; w.since = millis(); }
  return "";
}

String switchesTap(int idx, uint32_t rev) {
  Guard g;
  Switch* w = rev == s_rev ? visibleAt(idx) : nullptr;
  if (!w) return "List changed";
  const Device* d = findDevice(w->dev);
  return command(*w, !(d && (d->on >> (w->relay - 1) & 1)));
}

String switchesSet(int idx, bool on) {
  Guard g;
  return idx >= 0 && idx < (int)s_sw.size() ? command(s_sw[idx], on) : String("No such switch");
}

// ---- JSON and persistence --------------------------------------------------------------------
static const char* typeName(DevType t) { return t == DevType::Tasmota ? "tasmota" : "modbus"; }

static void listToJson(JsonArray arr, const std::vector<Switch>& list) {
  for (auto& w : list) {
    JsonObject o = arr.add<JsonObject>();
    o["t"] = typeName(w.type);
    o["d"] = w.dev;
    o["r"] = w.relay;
    o["n"] = w.label;
    o["v"] = w.visible ? 1 : 0;
  }
}

static bool parseList(const String& json, std::vector<Switch>& out, String& err) {
  JsonDocument j;
  if (deserializeJson(j, json) || !j.is<JsonArray>()) { err = "the switch list is not valid JSON"; return false; }
  if (j.size() > MAX_SWITCHES) { err = "at most " + String(MAX_SWITCHES) + " switches"; return false; }
  int row = 0;
  for (JsonVariantConst o : j.as<JsonArrayConst>()) {
    String at = "switch " + String(++row) + ": ";
    Switch w;
    String t = o["t"] | "";
    if (t == "modbus") w.type = DevType::Modbus;
    else if (t == "tasmota") w.type = DevType::Tasmota;
    else { err = at + "unknown device type"; return false; }
    w.dev = o["d"] | "";
    w.dev.trim();
    if (!validDeviceId(w.dev)) { err = at + "device ID must be 1-64 characters without spaces, / + #"; return false; }
    int r = o["r"] | 0;
    if (r < 1 || r > MAX_RELAYS) { err = at + "relay must be 1-32"; return false; }
    w.relay = r;
    w.label = o["n"] | "";
    w.label.trim();
    int chars = 0;
    for (size_t i = 0; i < w.label.length(); i++) {
      if ((unsigned char)w.label[i] < ' ') { err = at + "the name contains a control character"; return false; }
      chars += (w.label[i] & 0xC0) != 0x80;
    }
    if (chars > LABEL_MAX_CHARS) { err = at + "the name is longer than 24 characters"; return false; }
    w.visible = (o["v"] | 1) != 0;
    for (auto& x : out)
      if (x.dev == w.dev && x.relay == w.relay) { err = at + w.dev + " relay " + r + " is listed twice"; return false; }
    out.push_back(w);
  }
  return true;
}

static void apply(std::vector<Switch>& list) {       // caller holds the lock
  s_sw.swap(list);
  s_rev++;
  for (auto& w : s_sw) {
    Device* d = getDevice(w.dev);
    if (d && d->type == DevType::Unknown && w.type == DevType::Tasmota) {
      d->type = DevType::Tasmota;                    // so that its LWT triggers a state query
      if (s_mqttUp) queryTasmota(*d);
    }
  }
}

bool switchesFromJson(const String& json, String& err) {
  std::vector<Switch> list;
  if (!parseList(json, list, err)) return false;
  JsonDocument j;
  listToJson(j.to<JsonArray>(), list);
  String out;
  serializeJson(j, out);
  Preferences p;
  p.begin("sw", false);
  size_t n = p.putBytes("list", out.c_str(), out.length());   // replaced atomically by NVS
  p.end();
  if (n != out.length()) { err = "could not save (settings storage full)"; return false; }
  Guard g;
  apply(list);
  return true;
}

String switchesListJson() {
  JsonDocument j;
  JsonArray a = j.to<JsonArray>();
  { Guard g; listToJson(a, s_sw); }
  String out;
  serializeJson(j, out);
  return out;
}

String switchesStateJson() {
  JsonDocument j;
  JsonArray a = j.to<JsonArray>();
  {
    Guard g;
    for (auto& w : s_sw) {
      SwitchView v;
      makeView(w, v);
      JsonObject o = a.add<JsonObject>();
      o["label"] = v.label;   o["dev"]  = v.device;  o["why"]  = v.why;   o["vis"]  = w.visible;
      o["known"] = v.known;   o["on"]   = v.on;      o["pend"] = v.pending; o["fail"] = v.failed;
    }
  }
  String out;
  serializeJson(j, out);
  return out;
}

String switchesDevicesJson() {
  JsonDocument j;
  JsonArray a = j.to<JsonArray>();
  {
    Guard g;
    for (auto& d : s_dev) {
      if (d.type == DevType::Unknown) continue;
      JsonObject o = a.add<JsonObject>();
      o["t"] = typeName(d.type);
      o["d"] = d.id;
      o["name"] = d.name;
      o["loc"] = d.location;
      o["online"] = deviceOnline(d);
      JsonArray rel = o["relays"].to<JsonArray>();
      for (int i = 0; i < MAX_RELAYS; i++) {
        if (d.type == DevType::Modbus ? !(d.modEn >> (i / RELAYS_PER_MODULE) & 1) : !(d.known >> i & 1)) continue;
        JsonObject r = rel.add<JsonObject>();
        r["r"] = i + 1;
        r["n"] = i < (int)d.relayNames.size() ? d.relayNames[i] : String();
      }
    }
  }
  String out;
  serializeJson(j, out);
  return out;
}

void switchesBegin() {
  s_lock = xSemaphoreCreateMutex();
  s_cmds = xQueueCreate(MAX_SWITCHES + 16, sizeof(SwitchCommand));
  Preferences p;
  p.begin("sw", true);
  size_t n = p.getBytesLength("list");
  String json;
  if (n) {
    std::vector<char> buf(n + 1, 0);
    p.getBytes("list", buf.data(), n);
    json = buf.data();
  }
  p.end();
  std::vector<Switch> list;
  String err;
  if (n && !parseList(json, list, err)) {
    Serial.printf("[SW] saved switch list ignored: %s\n", err.c_str());
    list.clear();
  }
  Guard g;
  apply(list);
  Serial.printf("[SW] %u switches configured\n", (unsigned)s_sw.size());
}
