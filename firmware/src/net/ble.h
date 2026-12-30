// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#pragma once
#include <Arduino.h>

struct BleEvents {  // what Bluetooth tells the rest, all from blePoll()
  void (*line)(uint16_t conn, const String& line);  // a message from a computer
  void (*gone)(uint16_t conn);
  void (*message)();  // a phone's notification reached the inbox
};
void bleBegin(const BleEvents& events);
void blePoll();                                  // call from loop()
void bleSend(uint16_t conn, const String& line); // one JSON line to a computer
void bleDismiss(uint32_t uid);                   // clear a notification on the iPhone
void bleCall(bool accept);                       // answer the ringing call, or decline / hang up
void bleForgetAll();
int bleBondCount();  // saved pairings
void bleBonds(Print& out);  // the saved pairings, for finding out why one will not reconnect                             // erase all pairings
void bleDisconnect(uint16_t conn, bool forget);  // and keep it away until bleAcceptAll()
void bleAcceptAll();                             // let new and disconnected devices connect
void blePairing(bool on);                        // "Pair a device" is open: a Windows PC nearby offers to pair
void bleDisconnectAll();
void bleSetOn(bool on);  // off: not visible and nothing connected
bool bleOn();
int bleAway();                                   // how many you have disconnected
String bleAwayName(int i);
void bleAllow(int i);                            // let that one come back
bool bleFull();                                  // no room for another device
void bleRename(uint16_t conn, const String& name);
void bleText(const String& text);                // to the selected computer's clipboard
void bleHello(uint16_t conn, const String& name, const String& os);  // a bridge introduced itself
void bleActivity(uint16_t conn, uint32_t idleSeconds);  // keys and media follow the computer in use
void bleMedia(uint16_t usage);                   // media key to the selected device
// Play: a mouse and a game pad on the same connection, so nothing restarts. They go to the selected device.
void blePlay(bool on);  // on: answer quickly, and stay with the chosen device
bool bleMouse(uint8_t buttons, int8_t x, int8_t y, int8_t wheel);
void blePad(const uint8_t* report, size_t size);  // core/controller's pad report
void bleAction(const char* name);                // command for the selected computer's bridge
void bleMode(bool shuffle);                      // step shuffle (or repeat) to its next setting
void bleSeek(float seconds);                     // a computer: go to this second. An iPhone: skip 15 s (forward if positive)
uint32_t blePasskey();                           // non-zero while pairing is waiting
const char* bleName();
int bleRssi(uint16_t conn);  // how strongly a connected device is heard, in dBm

// Other Owlys nearby. With a card set, Owly shows it for a moment every two seconds and
// listens for theirs now and then, or all the time when eager; null stops both.
void bleCard(const uint8_t* card, bool eager);
bool bleHeard(uint8_t card[16], int& rssi);      // one card that was heard, if any
