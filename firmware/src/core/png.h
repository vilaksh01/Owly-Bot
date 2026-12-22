// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// A PNG of an RGB565 picture, such as a screenshot, packed with deflate's fixed codes (a flat screen
// comes to a few KB) and written a piece at a time from three rows of memory. No hardware here, so
// it is tested on a computer, by reading its output back with an inflater of its own.
#pragma once
#include <stddef.h>
#include <stdint.h>

typedef void (*PngSink)(const uint8_t* data, size_t length, void* user);

// Passes the whole file to `sink` in pieces. False if the picture is empty or too large for one PNG.
bool pngWrite(const uint16_t* pixels, int width, int height, PngSink sink, void* user);

// Checks a PNG as it is read back, piece by piece: the signature, every chunk's length and checksum,
// and an IEND that ends the file. Used to see that what the card holds is what was written.
class PngCheck {
 public:
  void feed(const uint8_t* data, size_t length);
  bool ok() const { return !bad_ && state_ == CHUNK_START && ended_; }

 private:
  enum State : uint8_t { SIGNATURE, CHUNK_START, HEAD, BODY, SUM } state_ = SIGNATURE;
  bool bad_ = false, ended_ = false;
  uint8_t at_ = 0, head_[8] = {}, sum_[4] = {};
  uint32_t left_ = 0, crc_ = 0;
  bool end_ = false;  // this chunk is IEND
};
