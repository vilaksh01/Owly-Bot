// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Owly as a remote, a mouse and a game pad, on the everyday connection.
#include <NimBLEHIDDevice.h>

#include "core/state.h"
#include "hal/power.h"
#include "net/ble.h"
#include "net/ble/inside.h"

namespace ble {
volatile bool playing = false;

namespace {
NimBLEHIDDevice* hid;
NimBLECharacteristic *mediaKeys, *mouseReport, *padInput;

// A remote (play, skip, volume), a mouse and a game pad. No keyboard, so phones keep their on-screen
// keyboard and computers do not ask to set one up.
uint8_t REPORT_MAP[] = {
    // 1: remote
    0x05, 0x0C, 0x09, 0x01, 0xA1, 0x01, 0x85, 0x01, 0x15, 0x00, 0x26,
    0xFF, 0x03, 0x19, 0x00, 0x2A, 0xFF, 0x03, 0x75, 0x10, 0x95, 0x01,
    0x81, 0x00, 0xC0,
    // 2: mouse, three buttons, movement and a wheel
    0x05, 0x01, 0x09, 0x02, 0xA1, 0x01, 0x85, 0x02, 0x09, 0x01, 0xA1, 0x00, 0x05, 0x09, 0x19, 0x01, 0x29, 0x03,
    0x15, 0x00, 0x25, 0x01, 0x95, 0x03, 0x75, 0x01, 0x81, 0x02, 0x95, 0x01, 0x75, 0x05, 0x81, 0x01, 0x05, 0x01,
    0x09, 0x30, 0x09, 0x31, 0x09, 0x38, 0x15, 0x81, 0x25, 0x7F, 0x75, 0x08, 0x95, 0x03, 0x81, 0x06, 0xC0, 0xC0,
    // 3: game pad, 16 buttons and two sticks
    0x05, 0x01, 0x09, 0x05, 0xA1, 0x01, 0x85, 0x03, 0x05, 0x09, 0x19, 0x01, 0x29, 0x10, 0x15, 0x00, 0x25, 0x01,
    0x75, 0x01, 0x95, 0x10, 0x81, 0x02, 0x05, 0x01, 0x15, 0x81, 0x25, 0x7F, 0x09, 0x30, 0x09, 0x31, 0x09, 0x32,
    0x09, 0x35, 0x75, 0x08, 0x95, 0x04, 0x81, 0x02, 0xC0};

class MediaCb : public NimBLECharacteristicCallbacks {
  void onSubscribe(NimBLECharacteristic*, NimBLEConnInfo& info, uint16_t value) override {
    if (value) post(Ev::MediaOn, info.getConnHandle());
  }
};
}  // namespace

void keysBegin() {
  hid = new NimBLEHIDDevice(server);
  hid->setManufacturer("Owly");
  hid->setPnp(0x02, 0x303A, 0x4001, 0x0100);
  hid->setHidInfo(0x00, 0x01);
  hid->setReportMap(REPORT_MAP, sizeof(REPORT_MAP));
  mediaKeys = hid->getInputReport(1);
  mediaKeys->setCallbacks(new MediaCb());
  mouseReport = hid->getInputReport(2);
  padInput = hid->getInputReport(3);
}

// What phones and computers show beside Owly's name in their battery and Bluetooth lists.
void keysPoll() {
  static uint32_t looked = 0;
  static int told = -1;
  if (millis() - looked < 5000) return;
  looked = millis();
  int now = batteryPercent();
  if (!hid || now <= 0 || now == told) return;
  hid->setBatteryLevel(told = now, true);
}
}  // namespace ble

using namespace ble;

void bleMedia(uint16_t usage) {
  if (st.target == NO_CONN) return;
  uint16_t up = 0;
  mediaKeys->notify((const uint8_t*)&usage, 2, st.target);
  delay(8);
  mediaKeys->notify((const uint8_t*)&up, 2, st.target);
}

void blePlay(bool on) {
  playing = on;
  if (st.target == NO_CONN) return;
  // 11.25 to 15 ms while playing, then back to the everyday 15 to 30
  server->updateConnParams(st.target, on ? 9 : 12, on ? 12 : 24, 0, 500);
}

bool bleMouse(uint8_t buttons, int8_t x, int8_t y, int8_t wheel) {
  uint8_t report[4] = {buttons, (uint8_t)x, (uint8_t)y, (uint8_t)wheel};
  return st.target == NO_CONN || mouseReport->notify(report, sizeof(report), st.target);
}

void blePad(const uint8_t* report, size_t size) {
  if (st.target != NO_CONN) padInput->notify(report, size, st.target);
}
