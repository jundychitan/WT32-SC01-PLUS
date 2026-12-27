/*
 * board_sc01plus.h - Display, backlight and touch of the Smart Panlee SC01 Plus
 * (ZX3D50CE08S, also sold as WT32-SC01 Plus). ESP32-S3, 3.5" 320x480 IPS.
 *
 *   LCD   ST7796UI, 8-bit 8080 bus: D0..D7 = 9, 46, 3, 8, 18, 17, 16, 15   WR = 47   RS/DC = 0
 *         RST = 4 (shared with the touch controller's reset), backlight = 45 (PWM)
 *   Touch FT6336U (FT5x06 family), I2C address 0x38: SDA = 6, SCL = 5, INT = 7
 *
 * Sources: RIOT-OS board page and published LovyanGFX configuration for this board (see README,
 * "Hardware"). Run the HardwareCheck sketch first to confirm them on your unit.
 *
 * All of these GPIOs are taken. In particular GPIO0 (BOOT) is the LCD RS line: never use it as a
 * button at run time.
 *
 * HardwareCheck/ has an identical copy (an Arduino sketch cannot include files outside its folder).
 */
#pragma once
#define LGFX_USE_V1
#include <LovyanGFX.hpp>

class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_ST7796  _panel;
  lgfx::Bus_Parallel8 _bus;
  lgfx::Light_PWM     _light;
  lgfx::Touch_FT5x06  _touch;

 public:
  LGFX() {
    {
      auto c = _bus.config();
      c.freq_write = 40000000;   // lower to 20000000 if the picture shows noise
      c.pin_wr = 47;
      c.pin_rd = -1;
      c.pin_rs = 0;
      c.pin_d0 = 9;
      c.pin_d1 = 46;
      c.pin_d2 = 3;
      c.pin_d3 = 8;
      c.pin_d4 = 18;
      c.pin_d5 = 17;
      c.pin_d6 = 16;
      c.pin_d7 = 15;
      _bus.config(c);
      _panel.setBus(&_bus);
    }
    {
      auto c = _panel.config();
      c.pin_cs = -1;
      c.pin_rst = 4;
      c.pin_busy = -1;
      c.panel_width = 320;
      c.panel_height = 480;
      c.offset_x = 0;
      c.offset_y = 0;
      c.offset_rotation = 0;
      c.readable = false;
      c.invert = true;           // colours look like a photo negative? flip this
      c.rgb_order = false;       // red and blue swapped? flip this
      c.dlen_16bit = false;
      c.bus_shared = false;
      _panel.config(c);
    }
    {
      auto c = _light.config();
      c.pin_bl = 45;
      c.invert = false;
      c.freq = 44100;
      c.pwm_channel = 7;
      _light.config(c);
      _panel.setLight(&_light);
    }
    {
      auto c = _touch.config();
      c.x_min = 0;
      c.x_max = 319;
      c.y_min = 0;
      c.y_max = 479;
      c.pin_int = 7;
      c.bus_shared = true;
      c.offset_rotation = 0;
      c.i2c_port = 1;
      c.i2c_addr = 0x38;
      c.pin_sda = 6;
      c.pin_scl = 5;
      c.freq = 400000;
      _touch.config(c);
      _panel.setTouch(&_touch);
    }
    setPanel(&_panel);
  }
};
