// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// What an iPhone's notification service (ANCS) sends, taken apart. It comes from outside, so nothing in it is trusted:
// a length can point past the end, and a reply can stop anywhere or arrive in pieces.
#pragma once
#include <stddef.h>
#include <stdint.h>

#include <string>

struct PhoneEvent {
  bool removed = false;      // taken away on the phone
  bool preexisting = false;  // it was there before we connected
  bool canAccept = false, canDecline = false;
  uint8_t category = 0;  // 1 incoming call, 2 missed call, 4 social, 6 email...
  uint32_t uid = 0;
};
bool phoneEvent(const uint8_t* data, size_t length, PhoneEvent& out);

struct PhoneNote {
  std::string app, title, body, date;  // the app by its bundle id, the date as "yyyyMMddTHHmmss"
};

// A reply to one question, put together from its pieces.
class PhoneReply {
 public:
  void start() { length = 0; }
  void add(const uint8_t* data, size_t size);
  // Each is true once all of it is here, and only for what was asked.
  bool note(uint32_t uid, PhoneNote& out) const;
  bool appName(const std::string& app, std::string& out) const;

 private:
  bool field(size_t& at, uint8_t& id, std::string& text) const;
  uint8_t bytes[900];
  size_t length = 0;
};
