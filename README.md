# Lighting Switch Panel (SC01 Plus)

A touchscreen switch panel for the relay controllers of
[`modbus_relayV2`](https://github.com/jundychitan/modbus_relayV2), running on the Smart Panlee **SC01 Plus**
(ZX3D50CE08S, also sold as WT32-SC01 Plus). It also switches Tasmota devices, like the
[lighting portal](https://github.com/jundychitan/WebServer_LightingAutomationV2). You choose in its web UI which
relays appear on the screen, under which name and in which order.

| Touchscreen | Web UI |
|---|---|
| ![Switch page](docs/panel.png) | ![Switch list](docs/web-switches.png) |

> **Status:** both sketches compile, and the screen, switch logic and web server were tested on a PC against a real
> MQTT broker and the simulators of the portal repo. **The firmware has not run on the board itself yet.** Start with
> [HardwareCheck](#2-check-the-hardware-first).

## 1. How it fits together

```
 SC01 Plus panel ──Wi-Fi──► MQTT broker ◄──── relay controller(s) ──RS485──► relay boards
   touch + web UI               ▲
                                └──────────── lighting portal, Tasmota devices
```

* The panel is only an MQTT client. It does **not** use its RS485 port: the relay controller must stay the only Modbus
  master on that bus, and schedules, restore and staggering stay in the controller.
* **A tile changes only when the device confirms**, as in the portal. While waiting it shows `...`; after 10 s without
  confirmation, *No response*. Commands are always `ON` or `OFF`, never `TOGGLE`.
* A tap is refused, with the reason, when the broker, controller or relay board is offline. Taps are never stored and
  sent later.

| Direction | Topic | Use |
|---|---|---|
| ← | `tele/<id>/heartbeat` | Finds controllers; relay names, states, installed and online boards. Offline after 35 s without one |
| ← | `tele/<id>/LWT` | Online / Offline |
| ← | `stat/<id>/relay/<n>` | Confirmed state |
| ← | `tele/<topic>/STATE`, `stat/<topic>/RESULT`, `stat/<topic>/POWER[n]` | Tasmota state |
| ← | `server_data/timeSync` | Clock (every 5 min from the portal) |
| → | `cmnd/<id>/relay/<n>`, `cmnd/<topic>/POWER[n]` | `ON` / `OFF` |
| → | `cmnd/<topic>/TelePeriod` (empty) | Asks a Tasmota device for its state |
| → | `panel/<panel id>/LWT` | The panel's own Online / Offline (retained). Not under `tele/`, so the portal doesn't mistake it for a controller |

In the portal's History, a switch made on the panel shows as a *device* action with source `mqtt`.

## 2. Check the hardware first

| Function | GPIO |
|---|---|
| LCD ST7796UI, 8-bit 8080 bus, D0-D7 | 9, 46, 3, 8, 18, 17, 16, 15 |
| LCD WR / RS (DC) / reset / backlight | 47 / 0 / 4 / 45 |
| Touch FT6336U, I2C 0x38: SDA / SCL / INT (reset shares GPIO4) | 6 / 5 / 7 |

These come from the [RIOT-OS board page](https://doc.riot-os.org/group__boards__esp32s3__wt32__sc01__plus.html) and a
[published LovyanGFX configuration for the Plus](https://gist.github.com/sukesh-ak/610508bc84779a26efdcf969bf51a2d1),
which agree. No source specific to revision **V16** was available, so confirm them on your unit:

1. Upload `HardwareCheck/HardwareCheck.ino` (settings below) and open the Serial Monitor at 115200.
2. Expect `I2C device at 0x38`, and note the flash size.
3. On the screen, each bar must have the colour written on it, the corner labels TL/TR/BL/BR must be in their corners,
   and a yellow dot must follow your finger.

| Problem | Change in `board_sc01plus.h` (both copies) |
|---|---|
| Colours look like a negative | `c.invert` |
| Red and blue swapped | `c.rgb_order` |
| Noise or wrong pixels | `c.freq_write = 20000000` |
| Blank screen, or no device at 0x38 | The pins differ: compare with the datasheet for your revision |

Differences from the relay controller's hardware: GPIO0 (BOOT) is an LCD line here, so it can't be the reset button,
and GPIO17/18 (the controller's RS485 pins) are LCD data lines.

## 3. Build and upload

1. Arduino IDE → Boards Manager: **esp32 by Espressif**. Tested with 3.3.12 and 4.0.0.
2. Library Manager:

   | Library | Author | Tested |
   |---|---|---|
   | LovyanGFX | lovyan03 | 1.3.2 |
   | PubSubClient | Nick O'Leary | 2.8 |
   | ArduinoJson | Benoit Blanchon | 7.4.3 |
   | ESP Async WebServer | ESP32Async | 3.12.1 |
   | Async TCP | ESP32Async | 3.6.1 |

3. Open `LightingSwitchPanel/LightingSwitchPanel.ino` and set, under Tools:

   | Setting | Value |
   |---|---|
   | Board | ESP32S3 Dev Module |
   | USB CDC On Boot | Enabled |
   | Partition Scheme | **Huge APP (3MB No OTA/1MB SPIFFS)**. The firmware is 1.3 MB and practically fills the default 1.3 MB scheme |
   | Flash Size | What HardwareCheck reported; 4MB also works on larger chips |
   | PSRAM | Disabled (not needed) |

4. Upload over USB-C. If the port doesn't appear or the upload fails: hold BOOT, tap RESET, release BOOT, upload again,
   then tap RESET. Changing the partition scheme on a later upload can erase the saved settings.

## 4. First setup

1. **Broker login.** The portal's Mosquitto setup has a `relay` login that may *not* send commands, so give the panel its
   own:

   ```bash
   sudo mosquitto_passwd /etc/mosquitto/lighting-portal.passwd panel
   ```

   Add this to `/etc/mosquitto/lighting-portal.acl`, then restart Mosquitto:

   ```
   user panel
   topic read tele/#
   topic read stat/#
   topic read server_data/#
   topic write cmnd/#
   topic write panel/#
   ```

   ```bash
   sudo systemctl restart mosquitto
   ```

   Without the right to write `cmnd/#`, the broker discards commands silently and tiles show *No response*.
2. Power up. The screen shows the setup Wi-Fi (name = MAC address, password `12345678`) and a QR code to join it.
3. Open `http://192.168.4.1` and log in as **admin / admin**.
4. **Config:** scan and add your Wi-Fi network(s), enter the broker and the `panel` login, set the timezone, then
   *Save & reboot*. The page waits for the panel to restart, then opens its login page. If the panel moved to another
   network than your phone or PC, join that network first; the page keeps trying.
5. The screen's **Info** page now shows the new address, with a QR code. Open it; on **Switches**, tick the relays you
   want, name and order them, and click **Save**. They appear on the screen at once.
6. Change the admin password (**Account**), and the setup AP password (**Config**; once changed it is no longer shown on
   the screen).

## 5. Using it

* **Touch:** tap a tile to switch. Slide off it before letting go to cancel. Swipe or use `<` `>` to turn pages.
* **Info page:** Wi-Fi network and signal strength (updated every 2 s), web address, MQTT status, ID and firmware. Excellent is
  -55 dBm or better, Good -67, Fair -78, below that Weak.
* **Blank screen:** the screen goes blank after 1 minute without a touch. The first touch only wakes it, wherever you
  touch; the next one switches. Change the time, or dim instead of blanking, in Config → Touchscreen.
* **Switch list:** up to 32 relays. Untick *Show* to hide one without losing its settings. A blank name follows the
  controller's own relay name. Names are at most 24 characters. The screen font has no accents, so `ñ` shows as `n`.
* **Display:** 4 to 12 tiles per page, brightness, blanking, 180° rotation. Applied without a reboot.
* **Wi-Fi:** up to 5 networks; the strongest in range is used, and the others are tried when it is lost. A static IP
  applies to network 1 only. The setup AP turns off 5 minutes after boot if connected, and returns after 60 s without Wi-Fi.
* **Roles:** *User* can operate switches from the web Dashboard; *Admin* can also change settings.
* **Factory reset:** Config → System. Without a login: hold a finger on the screen while powering up, for 10 s.

## 6. Storage and recovery

Everything is in NVS (`Preferences`) and survives reboots and power loss:

| Namespace | Contents |
|---|---|
| `cfg` | ID, name, Wi-Fi networks, IP, MQTT, time |
| `disp` | Display settings |
| `sw` | Switch list (one JSON blob, replaced as a whole) |
| `users` | Users, salted SHA-256 password hashes |

* Each form is checked completely before anything is saved. One invalid value leaves all saved settings as they were.
* Wi-Fi and MQTT passwords are never sent back to the browser, but are stored unencrypted in flash (as on the controller).
* Relay states are not stored. After a reconnect they come from the broker and the next heartbeat.
* Connecting to Wi-Fi or the broker never blocks the screen, which runs in its own task.

## 7. Test on the board

You can test without relays: run the portal repo's `npm run broker` and `npm run sim` (see its README).

| Do | Expect |
|---|---|
| Tap a tile | `...`, then the new state; the portal shows the same |
| Switch a relay from the portal or the controller's page | The tile follows |
| Unplug the controller | *Offline* within about 45 s; taps refused |
| Stop the broker, then start it | *No broker*, then correct states again without a reboot |
| Turn off the Wi-Fi router, then on | Reconnects by itself; the setup AP appears after 60 s |
| Change order, names or tiles per page in the web UI | Screen updates at once |
| Power-cycle | All settings kept |

The Serial Monitor logs `[WIFI]`, `[MQTT]` and `[SW]` lines for each step.

## 8. Limits

* Plain HTTP and unencrypted MQTT, like the controller: keep the panel on a trusted network.
* Anyone who can touch the screen can operate the switches; there is no PIN.
* No over-the-air update (the partition scheme has no room for it).
* A Tasmota device that is already running is found at its next report (up to 5 min), or add it by hand on *Switches*.

## 9. Code layout (`LightingSwitchPanel/`)

| File | Purpose |
|---|---|
| `board_sc01plus.h` | Display and touch pins |
| `config.h` | Limits and timing |
| `switches.*` | Switch list, device states, taps, confirmation |
| `ui.*` | Touchscreen (own task, the only user of the display) |
| `mqtt.*`, `wifi_net.*` | Broker and Wi-Fi, run by `loop()` |
| `web.*`, `web_pages.h` | JSON API and pages; handlers only check, store and queue |
| `settings.*` | NVS storage |
| `auth.*`, `timekeeping.*`, `logo.h` | From the relay controller (`auth.cpp` adapted to also build with core 4.x) |
