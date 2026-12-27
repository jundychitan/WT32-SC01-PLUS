#include "ui.h"
#include "board_sc01plus.h"
#include "config.h"
#include "mqtt.h"
#include "settings.h"
#include "switches.h"
#include "timekeeping.h"
#include "wifi_net.h"

static LGFX        tft;
static LGFX_Sprite s_tile(&tft);

// Same palette as the web UI. uint32_t = RGB888 for LovyanGFX.
static constexpr uint32_t C_BG = 0x0F172Au, C_CARD = 0x1E293Bu, C_LINE = 0x475569u, C_MUT = 0x94A3B8u, C_TXT = 0xF1F5F9u,
                          C_ON = 0x15803Du, C_ONLINE = 0x4ADE80u, C_ACC = 0x2563EBu, C_WARN = 0xB45309u, C_BAD = 0xF87171u;

static constexpr int W = 480, H = 320, TOP = 40, FOOT = 40, GAP = 8, SWIPE = 70;
static constexpr int MAX_TILES = 12;          // 4 x 3

enum class Page : uint8_t { Switches, Info };
static Page       s_page = Page::Switches;
static int        s_pageNo = 0;
static bool       s_full = true;              // redraw everything
static SwitchView s_shown[MAX_TILES];
static bool       s_shownPressed[MAX_TILES];
static bool       s_drawn[MAX_TILES];
static String     s_toast;
static uint32_t   s_toastAt = 0;

struct Layout { int cols, rows, per, count, pages, tw, th; };
static Layout layout() {
  Layout l;
  l.cols = g_disp.cols;
  l.rows = g_disp.rows;
  l.per = l.cols * l.rows;
  l.count = switchesVisibleCount();
  l.pages = l.count ? (l.count + l.per - 1) / l.per : 1;
  int foot = l.pages > 1 ? FOOT : 0;
  l.tw = (W - GAP * (l.cols + 1)) / l.cols;
  l.th = (H - TOP - foot - GAP * (l.rows + 1)) / l.rows;
  return l;
}
static int tileX(const Layout& l, int i) { return GAP + (i % l.cols) * (l.tw + GAP); }
static int tileY(const Layout& l, int i) { return TOP + GAP + (i / l.cols) * (l.th + GAP); }

// ---- text -------------------------------------------------------------------------------------
// The built-in fonts are ASCII. Show accented Latin letters without the accent, others as '?'.
static String ascii(const String& in) {
  static const char* L1 = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";   // U+00C0..U+00FF
  String out;
  for (size_t i = 0; i < in.length();) {
    uint8_t c = in[i++];
    if (c < 0x80) { out += (char)c; continue; }
    uint32_t cp = c & (c >= 0xF0 ? 0x07 : c >= 0xE0 ? 0x0F : 0x1F);
    while (i < in.length() && ((uint8_t)in[i] & 0xC0) == 0x80) cp = cp << 6 | ((uint8_t)in[i++] & 0x3F);
    if (cp >= 0xC0 && cp <= 0xFF) out += L1[cp - 0xC0];
    else if (cp == 0x2018 || cp == 0x2019) out += '\'';
    else if (cp == 0x2013 || cp == 0x2014) out += '-';
    else out += '?';
  }
  return out;
}

static String fit(LovyanGFX& g, String s, int width) {
  if (g.textWidth(s.c_str()) <= width) return s;
  while (s.length() && g.textWidth((s + "..").c_str()) > width) s.remove(s.length() - 1);
  return s + "..";
}

// Up to two centred lines, broken at a space where possible.
static void drawLabel(LovyanGFX& g, const String& s, int cx, int cy, int width, int lineH) {
  if (g.textWidth(s.c_str()) <= width) { g.drawString(s.c_str(), cx, cy); return; }
  int cut = -1;
  for (int i = 1; i < (int)s.length(); i++)
    if (s[i] == ' ' && g.textWidth(s.substring(0, i).c_str()) <= width) cut = i;
  if (cut < 0) { g.drawString(fit(g, s, width).c_str(), cx, cy); return; }
  g.drawString(s.substring(0, cut).c_str(), cx, cy - lineH / 2);
  g.drawString(fit(g, s.substring(cut + 1), width).c_str(), cx, cy + lineH / 2);
}

// ---- drawing ----------------------------------------------------------------------------------
static void tileBody(LovyanGFX& g, int x, int y, int w, int h, const SwitchView& v, bool pressed) {
  bool dead = v.why.length();
  uint32_t fill = v.failed ? 0x7F1D1Du : v.on ? (dead ? 0x14352Au : C_ON) : C_CARD;
  uint32_t edge = pressed ? C_TXT : v.failed ? C_BAD : v.pending ? C_WARN : v.on ? C_ONLINE : C_LINE;
  g.fillRect(x, y, w, h, C_BG);
  g.fillRoundRect(x, y, w, h, 12, edge);
  g.fillRoundRect(x + 2, y + 2, w - 4, h - 4, 10, fill);
  g.setTextDatum(middle_center);
  int cx = x + w / 2;
  g.setTextColor(dead ? C_MUT : C_TXT);
  g.setFont(w >= 200 ? &fonts::FreeSansBold12pt7b : &fonts::FreeSansBold9pt7b);
  bool low = h < 95;                           // 3 rows: tighter lines, state close to the bottom edge
  drawLabel(g, ascii(v.label), cx, y + (low ? 27 : h * 38 / 100), w - 16, w >= 200 ? 28 : low ? 19 : 22);
  // The state is written as well as coloured, so it does not depend on colour vision.
  const char* st = v.failed ? "No response" : v.pending ? "..." : dead ? v.why.c_str() : v.on ? "ON" : "OFF";
  bool big = !v.failed && !dead;
  g.setFont(big ? &fonts::FreeSansBold12pt7b : &fonts::FreeSans9pt7b);
  g.setTextColor(v.failed ? C_TXT : dead ? C_BAD : v.on ? C_TXT : C_MUT);
  g.drawString(fit(g, st, w - 12).c_str(), cx, low ? y + h - 17 : y + h * 78 / 100);
}

static void drawTile(const Layout& l, int slot, const SwitchView& v, bool pressed) {
  int x = tileX(l, slot), y = tileY(l, slot);
  if (s_tile.width() != l.tw || s_tile.height() != l.th) {
    s_tile.deleteSprite();
    s_tile.createSprite(l.tw, l.th);
  }
  if (s_tile.getBuffer()) {                    // off-screen first: no flicker
    tileBody(s_tile, 0, 0, l.tw, l.th, v, pressed);
    s_tile.pushSprite(x, y);
  } else {
    tileBody(tft, x, y, l.tw, l.th, v, pressed);
  }
}

static void drawTop() {
  static String shown;
  String clock = timeIsValid() ? timeLocalString().substring(11, 16) : String("--:--");
  bool wifi = networkStaConnected(), mq = mqttConnected();
  bool toast = s_toast.length() && millis() - s_toastAt < 2500;
  String key = clock + wifi + mq + (int)s_page + (toast ? s_toast : String());
  if (!s_full && key == shown) return;
  shown = key;
  tft.fillRect(0, 0, W, TOP, toast ? C_WARN : C_CARD);
  tft.setFont(&fonts::FreeSansBold9pt7b);
  tft.setTextColor(C_TXT);
  if (toast) {
    tft.setTextDatum(middle_center);
    tft.drawString(fit(tft, ascii(s_toast), W - 20).c_str(), W / 2, TOP / 2);
    return;
  }
  tft.setTextDatum(middle_left);
  tft.drawString(fit(tft, s_page == Page::Info ? String("Panel information") : ascii(g_cfg.deviceName), 210).c_str(), 12, TOP / 2);
  tft.setTextDatum(middle_center);
  tft.setTextColor(wifi ? C_ONLINE : C_BAD);
  tft.drawString("WiFi", 260, TOP / 2);
  tft.setTextColor(mq ? C_ONLINE : C_BAD);
  tft.drawString("MQTT", 318, TOP / 2);
  tft.setTextColor(C_TXT);
  tft.drawString(clock.c_str(), 380, TOP / 2);
  tft.fillRoundRect(416, 4, 60, TOP - 8, 8, C_ACC);
  tft.drawString(s_page == Page::Info ? "Back" : "Info", 446, TOP / 2);
}

static void drawFooter(const Layout& l) {
  if (l.pages < 2) return;
  int y = H - FOOT;
  tft.fillRect(0, y, W, FOOT, C_BG);
  tft.setTextDatum(middle_center);
  tft.setFont(&fonts::FreeSansBold12pt7b);
  for (int side = 0; side < 2; side++) {
    bool can = side ? s_pageNo < l.pages - 1 : s_pageNo > 0;
    int x = side ? W - 108 : 8;
    tft.fillRoundRect(x, y, 100, FOOT - 6, 8, can ? C_ACC : C_CARD);
    tft.setTextColor(can ? C_TXT : C_LINE);
    tft.drawString(side ? ">" : "<", x + 50, y + FOOT / 2 - 3);
  }
  tft.setFont(&fonts::FreeSans9pt7b);
  tft.setTextColor(C_MUT);
  tft.drawString(("Page " + String(s_pageNo + 1) + " of " + String(l.pages)).c_str(), W / 2, y + FOOT / 2 - 3);
}

static void line(int& y, const char* name, const String& value, uint32_t color = C_TXT) {
  tft.setTextDatum(middle_left);
  tft.setFont(&fonts::FreeSans9pt7b);
  tft.setTextColor(C_MUT);
  tft.drawString(name, 14, y);
  tft.setTextColor(color);
  tft.drawString(fit(tft, ascii(value), 198).c_str(), 112, y);
  y += 25;
}

// WiFi signal: bars, a word and dBm. Same levels as the scan list in the web UI.
static void drawSignal(int y, int rssi) {
  int level = rssi >= -55 ? 4 : rssi >= -67 ? 3 : rssi >= -78 ? 2 : 1;
  static const char* WORD[] = {"Weak", "Fair", "Good", "Excellent"};
  uint32_t color = level >= 3 ? C_ONLINE : level == 2 ? 0xFBBF24u : C_BAD;
  tft.fillRect(112, y - 11, 198, 23, C_BG);
  for (int i = 0; i < 4; i++) {
    int h = 5 + i * 4;
    tft.fillRect(112 + i * 7, y + 8 - h, 5, h, i < level ? color : C_LINE);
  }
  tft.setTextDatum(middle_left);
  tft.setFont(&fonts::FreeSans9pt7b);
  tft.setTextColor(C_TXT);
  tft.drawString((String(WORD[level - 1]) + ", " + rssi + " dBm").c_str(), 146, y);
}

// Shown on the info page and instead of an empty switch page: how to reach the web UI.
static void drawInfo(bool empty) {
  static String shown;
  String ip = networkStaIp(), ssid = networkSsid();
  bool ap = networkApActive(), mq = mqttConnected();
  bool defPass = g_cfg.apPass == AP_DEFAULT_PASSWORD;     // a changed password is never displayed
  String key = ip + ssid + ap + mq + empty;
  static int signalY = 0, shownRssi = 0;                  // signalY 0 = no signal row
  static uint32_t rssiAt = 0;
  if (!s_full && key == shown) {
    if (signalY && millis() - rssiAt >= 2000) {           // redraw only this row: no flicker
      rssiAt = millis();
      int rssi = networkRssi();                           // 0 = just disconnected
      if (rssi && rssi != shownRssi) drawSignal(signalY, shownRssi = rssi);
    }
    return;
  }
  shown = key;
  tft.fillRect(0, TOP, W, H - TOP, C_BG);
  int y = TOP + 22;
  if (empty) {
    tft.setFont(&fonts::FreeSansBold9pt7b);
    tft.setTextColor(C_TXT);
    tft.setTextDatum(middle_left);
    tft.drawString("No switches yet. Choose them in", 14, y);
    tft.drawString("the web page (Switches tab).", 14, y + 22);
    y += 52;
  }
  line(y, "WiFi", ssid.length() ? ssid : String("not connected"), ssid.length() ? C_TXT : C_BAD);
  signalY = 0;
  if (int rssi = networkRssi()) {
    signalY = y;
    line(y, "Signal", "");
    drawSignal(signalY, shownRssi = rssi);
    rssiAt = millis();
  }
  if (ip.length()) {
    line(y, "Web page", "http://" + ip);
    line(y, "or", "http://" + g_cfg.deviceId + ".local");
  }
  if (ap) {
    line(y, "Setup WiFi", g_macStr);
    line(y, "Password", defPass ? String(AP_DEFAULT_PASSWORD) : String("(set in Config)"));
    if (!ip.length()) line(y, "Web page", "http://192.168.4.1");
  }
  if (!empty) {
    line(y, "MQTT", mq ? "connected" : "not connected", mq ? C_ONLINE : C_BAD);
    line(y, "ID", g_cfg.deviceId);
    line(y, "Firmware", FW_VERSION);
  }
  // QR: opens the web page, or joins the setup WiFi while there is no other way in
  String qr = ip.length() ? "http://" + ip : ap ? "WIFI:T:WPA;S:" + g_macStr + ";" + (defPass ? "P:" AP_DEFAULT_PASSWORD ";" : "") + ";" : String();
  if (qr.length()) {
    tft.fillRect(318, TOP + 14, 152, 152, 0xFFFFFFu);
    tft.qrcode(qr.c_str(), 326, TOP + 22, 136, 4);
    tft.setTextDatum(middle_center);
    tft.setFont(&fonts::FreeSans9pt7b);
    tft.setTextColor(C_MUT);
    tft.drawString(ip.length() ? "Open web page" : "Join setup WiFi", 394, TOP + 182);
  }
}

// ---- touch ------------------------------------------------------------------------------------
static int tileAt(const Layout& l, int x, int y) {
  int n = min(l.per, l.count - s_pageNo * l.per);
  for (int i = 0; i < n; i++) {
    int tx = tileX(l, i), ty = tileY(l, i);
    if (x >= tx && x < tx + l.tw && y >= ty && y < ty + l.th) return i;
  }
  return -1;
}

static void toast(const String& s) { s_toast = s; s_toastAt = millis(); }

static void turnPage(const Layout& l, int by) {
  int p = constrain(s_pageNo + by, 0, l.pages - 1);
  if (p != s_pageNo) { s_pageNo = p; s_full = true; }
}

static void uiTask(void*) {
  uint32_t rev = 0, lastTouch = millis(), lastPoll = 0;
  int lastCount = -1;
  DisplaySettings disp = g_disp;
  bool dimmed = false, down = false, swallow = false;
  int x0 = 0, y0 = 0, x1 = 0, y1 = 0, pressed = -1;
  uint8_t upCount = 0;

  for (;; vTaskDelay(pdMS_TO_TICKS(15))) {
    uint32_t now = millis();

    // Settings or switch list changed in the web UI: apply now
    DisplaySettings d = g_disp;
    if (d.cols != disp.cols || d.rows != disp.rows || d.flip != disp.flip || d.brightness != disp.brightness ||
        d.dimLevel != disp.dimLevel || d.dimAfterS != disp.dimAfterS) {
      disp = d;
      tft.setRotation(d.flip ? 3 : 1);
      tft.setBrightness(d.brightness * 255 / 100);
      dimmed = false;
      lastTouch = now;                        // so the new brightness can be judged
      s_full = true;
    }
    uint32_t r = switchesRevision();
    Layout l = layout();
    if (r != rev || l.count != lastCount) {
      rev = r;
      lastCount = l.count;
      pressed = -1;
      s_full = true;
    }
    if (s_pageNo >= l.pages) { s_pageNo = l.pages - 1; s_full = true; }

    // Touch: act on release, so a finger can slide off a tile to cancel
    int32_t tx, ty;
    bool touch = tft.getTouch(&tx, &ty) > 0;
    if (touch) upCount = 0;
    else if (down && ++upCount < 2) touch = true, tx = x1, ty = y1;     // ignore one missed sample
    if (touch) {
      lastTouch = now;
      x1 = tx; y1 = ty;
      if (!down) {
        down = true;
        x0 = tx; y0 = ty;
        swallow = dimmed;                     // the first touch only wakes the screen
        if (dimmed) { dimmed = false; tft.setBrightness(disp.brightness * 255 / 100); }
        pressed = !swallow && s_page == Page::Switches ? tileAt(l, tx, ty) : -1;
      } else if (pressed >= 0 && tileAt(l, tx, ty) != pressed) pressed = -1;
    } else if (down) {
      down = false;
      int dx = x1 - x0;
      if (swallow) {
      } else if (y0 < TOP + 4 && x0 > 400) {
        if (y1 < TOP + 20 && x1 > 390) { s_page = s_page == Page::Info ? Page::Switches : Page::Info; s_full = true; }
      } else if (s_page == Page::Switches) {
        if (pressed >= 0) {
          String why = switchesTap(s_pageNo * l.per + pressed, rev);
          if (why.length()) toast("Not switched: " + why);
        } else if (abs(dx) > SWIPE && abs(dx) > 2 * abs(y1 - y0)) turnPage(l, dx < 0 ? 1 : -1);
        else if (l.pages > 1 && y0 >= H - FOOT) { if (x0 < 120) turnPage(l, -1); else if (x0 > W - 120) turnPage(l, 1); }
      }
      pressed = -1;
      lastPoll = 0;
    }
    if (!dimmed && disp.dimAfterS && now - lastTouch > disp.dimAfterS * 1000UL) {
      dimmed = true;
      tft.setBrightness(disp.dimLevel * disp.brightness / 100 * 255 / 100);
    }

    // Draw what changed
    bool info = s_page == Page::Info || l.count == 0;
    if (s_full) tft.fillRect(0, TOP, W, H - TOP, C_BG);
    if (s_full || now - lastPoll > 100 || lastPoll == 0 || down) {
      lastPoll = now ? now : 1;
      drawTop();
      if (info) drawInfo(s_page != Page::Info);
      else {
        if (s_full) { memset(s_drawn, 0, sizeof(s_drawn)); drawFooter(l); }
        for (int i = 0; i < l.per; i++) {
          SwitchView v;
          if (!switchesView(s_pageNo * l.per + i, v)) break;
          bool pr = pressed == i;
          if (s_drawn[i] && s_shownPressed[i] == pr && s_shown[i] == v) continue;
          drawTile(l, i, v, pr);
          s_shown[i] = v;
          s_shownPressed[i] = pr;
          s_drawn[i] = true;
        }
      }
      s_full = false;
    }
  }
}

// Finger on the screen while powering up, held for FACTORY_RESET_HOLD_MS: erase all settings.
static void powerUpReset() {
  int32_t x, y;
  delay(150);
  if (!tft.getTouch(&x, &y)) return;
  tft.setTextDatum(middle_center);
  tft.setTextColor(C_TXT);
  tft.setFont(&fonts::FreeSansBold12pt7b);
  tft.drawString("Factory reset", W / 2, 90);
  tft.setFont(&fonts::FreeSans9pt7b);
  tft.drawString("Keep holding to erase all settings. Let go to cancel.", W / 2, 130);
  tft.drawRect(60, 170, 360, 24, C_LINE);
  uint32_t t0 = millis(), seen = t0;
  while (millis() - seen < 200) {
    if (tft.getTouch(&x, &y)) seen = millis();
    uint32_t held = millis() - t0;
    tft.fillRect(62, 172, min<uint32_t>(held, FACTORY_RESET_HOLD_MS) * 356 / FACTORY_RESET_HOLD_MS, 20, C_BAD);
    if (held >= FACTORY_RESET_HOLD_MS) {
      settingsFactoryReset();
      tft.fillScreen(C_BG);
      tft.setTextColor(C_TXT);
      tft.drawString("Settings erased. Restarting...", W / 2, H / 2);
      Serial.println("[SYS] factory reset from the touchscreen");
      delay(1500);
      ESP.restart();
    }
    delay(20);
  }
  tft.fillScreen(C_BG);
}

void uiBegin() {
  if (!tft.init()) Serial.println("[UI] display init failed - run the HardwareCheck sketch");
  tft.setRotation(g_disp.flip ? 3 : 1);
  tft.setBrightness(g_disp.brightness * 255 / 100);
  tft.fillScreen(C_BG);
  s_tile.setColorDepth(16);
  powerUpReset();
  // Above loop() (priority 1) on the same core, so a blocking broker connection cannot freeze the screen.
  xTaskCreatePinnedToCore(uiTask, "ui", 10240, nullptr, 2, nullptr, 1);
}
