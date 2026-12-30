// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// A signed update is the program with a seal on its end: eight letters and the signature (tools/sign_firmware.py). The
// file arrives in pieces of any size, so the last bytes are held back until it is known whether they are the seal.
#pragma once
#include <stddef.h>
#include <stdint.h>

class UpdateSeal {
 public:
  static const size_t MARK = 8, SIGNATURE = 64, SIZE = MARK + SIGNATURE;
  typedef bool (*Sink)(const uint8_t* data, size_t len);  // takes the program, without the seal

  void start() { held_ = 0; }
  bool feed(const uint8_t* data, size_t len, Sink sink);
  // The end of the file. True in `sealed` if it had a seal; if not, the bytes held back were program and go on too.
  bool finish(Sink sink, bool& sealed);
  const uint8_t* signature() const { return hold_ + MARK; }  // r then s, when sealed

 private:
  uint8_t hold_[SIZE] = {};
  size_t held_ = 0;
};
