/*
 * wifi_net.h - WiFi station (several known networks) + configuration access point + mDNS.
 *
 *  - AP: SSID = MAC, http://192.168.4.1. Up for 5 min after boot, then off if "AP auto-off" is set AND
 *    the station is connected. Comes back after 60 s without WiFi, so the unit is always reachable.
 *  - Station: scans, then tries the known networks that are in range, strongest first, then the ones
 *    not seen (hidden SSIDs). Starts over when the connection is lost.
 *  - Everything runs in networkLoop(); networkRequestScan() may be called from any task.
 */
#pragma once
#include <Arduino.h>

void   networkBegin();
void   networkLoop();
bool   networkStaConnected();
bool   networkApActive();
bool   networkConfigured();       // at least one known network
String networkStaIp();            // "" while not connected
String networkSsid();             // "" while not connected
int    networkRssi();
String networkIpJson();           // {"mode","ssid","ip","mask","gw","dns1","dns2"}
void   networkRequestScan();
String networkScanJson();         // {"state":"idle|scanning|done|failed","networks":[{ssid,rssi,ch,open}]}
