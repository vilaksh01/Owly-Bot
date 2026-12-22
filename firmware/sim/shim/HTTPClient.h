// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// No network in the emulator yet: a request fails as it does with Wi-Fi off.
#pragma once
#include <Arduino.h>
#include <WiFiClientSecure.h>
struct HTTPClient {
  bool begin(WiFiClient&, const String&) { return false; }
  void setTimeout(int) {}
  void setConnectTimeout(int) {}
  void addHeader(const String&, const String&) {}
  int GET() { return -1; }
  int POST(const String&) { return -1; }
  int getSize() { return 0; }
  String getString() { return String(); }
  WiFiClient* getStreamPtr() { static WiFiClient c; return &c; }
  bool connected() { return false; }
  void end() {}
};
