// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/update/update_seal.h"

#include <string.h>

static const char SEAL[] = "OWLYSIG1";

bool UpdateSeal::feed(const uint8_t* data, size_t len, Sink sink) {
  if (held_ + len <= SIZE) {
    if (len) memcpy(hold_ + held_, data, len);
    held_ += len;
    return true;
  }
  size_t over = held_ + len - SIZE;  // this many bytes, held ones first, can no longer be the seal
  size_t old = over < held_ ? over : held_;
  if (old && !sink(hold_, old)) return false;
  memmove(hold_, hold_ + old, held_ - old);
  held_ -= old;
  size_t fresh = over - old;
  if (fresh && !sink(data, fresh)) return false;
  memcpy(hold_ + held_, data + fresh, len - fresh);
  held_ += len - fresh;
  return true;
}

bool UpdateSeal::finish(Sink sink, bool& sealed) {
  sealed = held_ == SIZE && memcmp(hold_, SEAL, MARK) == 0;
  return sealed || !held_ || sink(hold_, held_);
}
