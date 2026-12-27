/*
 * HardwareCheck - run this once on a new SC01 Plus before the real firmware.
 *
 * Serial Monitor (115200): chip, real flash size, PSRAM, I2C scan (expect 0x38 = touch).
 * Screen: colour bars that name their colour, corner labels, and a dot under your finger.
 *
 * Board: ESP32S3 Dev Module, USB CDC On Boot: Enabled, Partition: Huge APP. Library: LovyanGFX.
 */
#include <Arduino.h>
#include <Wire.h>
#include "board_sc01plus.h"

static LGFX tft;

static void report() {
  Serial.printf("\nChip %s rev %d, flash %u MB, PSRAM %u KB (0 = none or disabled in Tools)\n", ESP.getChipModel(),
                ESP.getChipRevision(), (unsigned)(ESP.getFlashChipSize() >> 20), (unsigned)(ESP.getPsramSize() >> 10));
}

void setup() {
  Serial.begin(115200);
  delay(1500);                       // time for USB CDC to connect
  report();

  // The touch reset shares GPIO4 with the LCD: release it before scanning.
  pinMode(4, OUTPUT);
  digitalWrite(4, LOW);  delay(10);
  digitalWrite(4, HIGH); delay(300);
  Wire.begin(6, 5, 100000);
  int found = 0;
  for (uint8_t a = 8; a < 0x78; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) {
      Serial.printf("I2C device at 0x%02X%s\n", a, a == 0x38 ? "  <- touch controller, as expected" : "");
      found++;
    }
  }
  if (!found) Serial.println("No I2C device found: touch pins or controller differ on this unit");
  Wire.end();

  Serial.printf("Display init: %s (it cannot detect a missing panel: look at the screen)\n", tft.init() ? "ok" : "FAILED");
  tft.setRotation(1);
  tft.setBrightness(200);
  tft.fillScreen(TFT_BLACK);
  const uint16_t col[] = {TFT_RED, TFT_GREEN, TFT_BLUE, TFT_WHITE, TFT_BLACK};
  const char* nam[] = {"RED", "GREEN", "BLUE", "WHITE", "BLACK"};
  tft.setTextDatum(middle_center);
  tft.setFont(&fonts::FreeSansBold12pt7b);
  for (int i = 0; i < 5; i++) {
    tft.fillRect(i * 96, 40, 96, 120, col[i]);
    tft.setTextColor(i == 3 || i == 1 ? TFT_BLACK : TFT_WHITE);
    tft.drawString(nam[i], i * 96 + 48, 100);
  }
  tft.setTextColor(TFT_WHITE);
  tft.setFont(&fonts::FreeSans9pt7b);
  tft.drawString("Touch the screen: a dot must follow your finger", 240, 200);
  tft.drawString("TL", 14, 12);  tft.drawString("TR", 465, 12);
  tft.drawString("BL", 14, 306); tft.drawString("BR", 465, 306);
}

void loop() {
  int32_t x, y;
  static uint32_t last = 0;
  if (tft.getTouch(&x, &y)) {
    tft.fillCircle(x, y, 4, TFT_YELLOW);
    if (millis() - last > 200) { last = millis(); Serial.printf("touch x=%d y=%d (landscape 480x320)\n", (int)x, (int)y); }
  }
  static uint32_t rep = 0;
  if (millis() - rep > 10000) { rep = millis(); report(); }
  delay(10);
}
