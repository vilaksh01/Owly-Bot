// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// What the files of Bluetooth share. Everything else uses net/ble.h.
//
// Three tasks are involved. NimBLE's own task only queues events. loop() owns all state. Calls that wait for the other end
// (discovery, reads, writes) run in the worker task, so a slow phone can never freeze the screen.
#pragma once
#include <Arduino.h>
#include <NimBLEDevice.h>

namespace ble {
const uint16_t NO_CONN = 0xFFFF;
const char NUS_SERVICE[] = "6e400001-b5a3-f393-e0a9-e50e24dcca9e";
const char ANCS_SERVICE[] = "7905F431-B5CE-4E99-A40F-4B1E122D00D0";

// ---- ble.cpp: links, and messages with computers ----
struct Link {
  uint16_t conn = NO_CONN;
  String rx, name, os;
  NimBLEAddress address;  // identity, stable across reconnects
  bool bridge = false, media = false, probing = false;
  uint8_t tries = 0, limit = 3;  // looking for the iPhone's message service
  uint32_t probeAt = 0;
  uint32_t activeMs = 0;  // when its keyboard or mouse was last used, as its bridge says
};
extern Link links[CONFIG_BT_NIMBLE_MAX_CONNECTIONS];
extern NimBLEServer* server;
extern volatile bool radioOn;
extern volatile uint32_t passkey;  // the code on screen while something pairs, or 0
Link* linkFor(uint16_t conn, bool create);
void listDevices();  // rebuilds the list the screens use
void messageCame();  // a phone's notification has reached the inbox

enum class Ev : uint8_t { Rx, Secured, Gone, AncsSource, AncsData, MediaOn, Probed, NowPlayingInfo, PhoneTime, Commands };
void post(Ev type, uint16_t conn, const uint8_t* data = nullptr, size_t len = 0);  // from any task, to blePoll()

// ---- ble_worker.cpp: what waits for the other end ----
enum class Do : uint8_t { Probe, Write, Remote, Drop };
const size_t JOB_BYTES = 64;
void workerBegin();
void queue(Do what, uint16_t conn = NO_CONN, const uint8_t* data = nullptr, size_t len = 0);
// What a probe answers: data[0], then the clock (phone) or the device name (others).
enum : uint8_t { NOT_A_PHONE, IS_PHONE, PHONE_NOT_ALLOWED };

// ---- ble_phone.cpp: the iPhone's notifications, calls, clock and player ----
extern uint16_t phoneConn;
void phoneEventCame(Ev type, uint16_t conn, const uint8_t* data, size_t len);
void phonePoll();
void phoneGone();

// ---- ble_keys.cpp: Owly as a remote, a mouse and a game pad ----
extern volatile bool playing;  // Play mode wants quick answers. Read by NimBLE's task too
void keysBegin();
void keysPoll();

// ---- ble_air.cpp: what Owly says to everyone, and hears ----
void airBegin();
void airPoll();
}  // namespace ble
