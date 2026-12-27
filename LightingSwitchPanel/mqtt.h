/*
 * mqtt.h - Broker connection. Protocol: modbus_relayV2 README section 5, and Tasmota's POWER commands.
 *
 *  Subscribed   tele/+/+         heartbeat, LWT (controllers), STATE, LWT (Tasmota)
 *               stat/+/relay/+   controllers' confirmed relay states (retained)
 *               stat/+/+         Tasmota RESULT, POWER<n>
 *               <time topic>     server_data/timeSync
 *  Published    cmnd/<id>/relay/<n>        ON | OFF
 *               cmnd/<topic>/POWER[<n>]    ON | OFF
 *               cmnd/<topic>/TelePeriod    (empty) asks a Tasmota device for its state
 *               panel/<this id>/LWT        Online | Offline (retained). Deliberately not under tele/,
 *                                          so the web portal does not take the panel for a controller.
 */
#pragma once
#include <Arduino.h>

void   mqttBegin();
void   mqttLoop();
bool   mqttConnected();
String mqttStatusText();          // plain-language status for the web UI
