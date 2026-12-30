// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/text/phone_messages.h"

#include <string.h>

#include <algorithm>

static uint32_t number(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

bool phoneEvent(const uint8_t* data, size_t length, PhoneEvent& out) {
  if (length < 8) return false;
  out.removed = data[0] == 2;
  out.preexisting = data[1] & 0x04, out.canAccept = data[1] & 0x08, out.canDecline = data[1] & 0x10;
  out.category = data[2];
  out.uid = number(data + 4);
  return true;
}

void PhoneReply::add(const uint8_t* data, size_t size) {
  size = std::min(size, sizeof(bytes) - length);
  if (!size) return;
  memcpy(bytes + length, data, size);
  length += size;
}

// What each part of a reply looks like: which it is, its length in two bytes, and that many bytes.
bool PhoneReply::field(size_t& at, uint8_t& id, std::string& text) const {
  if (at + 3 > length) return false;
  size_t size = bytes[at + 1] | bytes[at + 2] << 8;
  if (at + 3 + size > length) return false;
  id = bytes[at];
  text.assign((const char*)bytes + at + 3, size);
  at += 3 + size;
  return true;
}

bool PhoneReply::note(uint32_t uid, PhoneNote& out) const {
  if (length < 5 || bytes[0] != 0 || number(bytes + 1) != uid) return false;
  PhoneNote found;
  size_t at = 5;
  for (int k = 0; k < 4; k++) {
    uint8_t id;
    std::string text;
    if (!field(at, id, text)) return false;
    if (id == 0) found.app = text;
    if (id == 1) found.title = text;
    if (id == 3) found.body = text;
    if (id == 5) found.date = text;
  }
  out = found;
  return true;
}

bool PhoneReply::appName(const std::string& app, std::string& out) const {
  size_t at = 1 + app.size() + 1;  // 1, the bundle id, and a zero
  if (length < at || bytes[0] != 1 || memcmp(bytes + 1, app.c_str(), app.size() + 1) != 0) return false;
  uint8_t id;
  return field(at, id, out);
}
