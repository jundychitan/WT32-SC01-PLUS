/*
 * switches.h - The switch list, the live state of the devices behind it, and taps.
 *
 * Thread-safe: called from the UI task (view, tap), loop() (MQTT messages, commands) and the web
 * server task (JSON). Nothing here blocks or talks to the network; a tap only queues a command that
 * loop() publishes.
 *
 * A switch shows a new state only after the device has confirmed it, as in the web portal.
 */
#pragma once
#include <Arduino.h>
#include "config.h"

enum class DevType : uint8_t { Unknown = 0, Modbus = 1, Tasmota = 2 };

struct SwitchView {
  String label;             // display name, else the controller's relay name, else "Relay n"
  String device;            // device name (or ID)
  String why;               // why it cannot be switched; "" = it can
  bool known = false;       // state known
  bool on = false;
  bool pending = false;     // command sent, waiting for the device
  bool failed = false;      // not confirmed in time
  bool operator==(const SwitchView& o) const {
    return known == o.known && on == o.on && pending == o.pending && failed == o.failed &&
           label == o.label && device == o.device && why == o.why;
  }
};

struct SwitchCommand { char topic[DEVICE_ID_MAX + 24]; char payload[4]; };

void     switchesBegin();                       // load the list from NVS
uint32_t switchesRevision();                    // changes whenever the list is replaced
int      switchesVisibleCount();
bool     switchesView(int visibleIdx, SwitchView& out);
// Switch the visible tile over. rev = switchesRevision() when the tile was drawn: a tap on a list
// that has just been replaced is dropped rather than switching the wrong light.
// Returns "" if a command was queued, else the reason why not.
String   switchesTap(int visibleIdx, uint32_t rev);
String   switchesSet(int listIdx, bool on);     // web UI, index in the full list

// loop() side
void switchesMqttUp(bool up);                   // broker connected / lost
void switchesOnMessage(const char* topic, const char* payload, size_t len);
bool switchesNextCommand(SwitchCommand& out);
void switchesLoop();

// Web side
String switchesListJson();                      // the configured list
String switchesStateJson();                     // the list with live state
String switchesDevicesJson();                   // devices heard on the broker, with their relays
bool   switchesFromJson(const String& json, String& err);   // validate all, save, then apply
