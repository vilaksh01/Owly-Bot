// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Wi-Fi: join a network or make a hotspot, and have a small control page served on it (services/web.h).
// The page needs the PIN shown on the device. Wi-Fi is off until you turn it on.
#pragma once
#include <Arduino.h>

enum class NetMode : uint8_t { Off, Station, Hotspot };

struct NetPage {  // whoever serves the page: started and stopped with the network, polled while it is up
  void (*start)();
  void (*poll)();
  void (*stop)();
};
void netBegin(const NetPage& page);
void netUsed();  // somebody is using the page: Wi-Fi goes off after 15 quiet minutes
void netPoll();  // call from loop()
void netTimezone(long offsetSeconds);  // learned from a computer or the web page
void netSetZone(long offsetSeconds);   // chosen on Owly: the clock moves with it
bool netZoneKnown();
void netAskTime();                     // ask the internet again at the next chance
long netZone();                        // seconds east of UTC, 0 if not known
void netStation();  // join the network used last
void netJoin(const String& name);  // join a remembered one
void netAuto();     // look around and join the strongest remembered one
bool netKnown(const String& name);
void netForget(const String& name);
int netKnownCount();
String netKnownName(int i);
String netFailed();  // the network that last refused us, or ""
void netHotspot();
void netOff();
NetMode netMode();
bool netOnline();     // joined to a network
String netName();     // the network joined, or the hotspot's name
String netKey();      // the hotspot's password
String netAddress();  // "192.168.4.1", or "" while connecting
String netWebName();  // "owly-3a7f.local": the same page by name, where the other side can look names up
String netPin();      // asked for by the web page; new at every start
const char* netProblem();
void netDoneLooking();  // the Wi-Fi screen was left: switch the radio off if it only scanned

String netSaved();  // the saved network's name, or ""
void netSave(const String& name, const String& password);
void netScan(bool keepProblem = false);  // in the background
int netScanCount();  // -1 while scanning
String netScanName(int i);
bool netScanLocked(int i);
