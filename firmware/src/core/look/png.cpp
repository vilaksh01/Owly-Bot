// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/look/png.h"

#include <stdlib.h>
#include <string.h>

namespace {
const size_t CHUNK = 4096;  // packed bytes gathered before a piece of the image data goes out

uint32_t crcUpdate(uint32_t crc, const uint8_t* p, size_t n) {
  static const uint32_t nibble[16] = {0x00000000, 0x1DB71064, 0x3B6E20C8, 0x26D930AC, 0x76DC4190, 0x6B6B51F4,
                                      0x4DB26158, 0x5005713C, 0xEDB88320, 0xF00F9344, 0xD6D6A3E8, 0xCB61B38C,
                                      0x9B64C2B0, 0x86D3D2D4, 0xA00AE278, 0xBDBDF21C};
  for (size_t i = 0; i < n; i++) {
    crc ^= p[i];
    crc = (crc >> 4) ^ nibble[crc & 15];
    crc = (crc >> 4) ^ nibble[crc & 15];
  }
  return crc;
}

void be32(uint8_t* p, uint32_t v) {
  p[0] = v >> 24, p[1] = v >> 16, p[2] = v >> 8, p[3] = v;
}

struct Out {
  PngSink sink;
  void* user;
  uint32_t crc;
  void put(const uint8_t* p, size_t n) { sink(p, n, user); }
  void data(const uint8_t* p, size_t n) {  // inside a chunk: counted in its checksum
    crc = crcUpdate(crc, p, n);
    sink(p, n, user);
  }
  void start(uint32_t length, const char* type) {
    uint8_t head[8];
    be32(head, length);
    for (int i = 0; i < 4; i++) head[4 + i] = type[i];
    put(head, 4);
    crc = 0xFFFFFFFF;
    data(head + 4, 4);
  }
  void end() {
    uint8_t tail[4];
    be32(tail, ~crc);
    put(tail, 4);
  }
};

// Deflate with the fixed codes, which need no tables. A repeat of the byte before, or of the pixel
// before, costs a few bits, so the flat colour of a screen shrinks to very little.
struct Deflate {
  Out* out;
  uint8_t* held;
  size_t count;
  uint32_t bits;
  int have;
  Deflate(Out* o, uint8_t* h) : out(o), held(h), count(0), bits(0), have(0) {}
  void flush() {
    if (!count) return;
    out->start((uint32_t)count, "IDAT");
    out->data(held, count);
    out->end();
    count = 0;
  }
  void byte(uint8_t b) {
    held[count++] = b;
    if (count == CHUNK) flush();
  }
  void put(uint32_t value, int length) {  // least significant bit first
    bits |= value << have;
    have += length;
    while (have >= 8) byte(bits & 255), bits >>= 8, have -= 8;
  }
  void code(uint32_t value, int length) {  // Huffman codes go most significant bit first
    uint32_t turned = 0;
    for (int i = 0; i < length; i++) turned = turned << 1 | (value >> i & 1);
    put(turned, length);
  }
  void literal(uint8_t v) { v < 144 ? code(0x30 + v, 8) : code(0x190 + v - 144, 9); }
  void repeat(int length, int distance) {  // distance 1 or 3, which are the codes 0 and 2 without extra bits
    static const uint16_t base[29] = {3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27,
                                      31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
    static const uint8_t extra[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
    int i = 28;
    while (base[i] > length) i--;
    int symbol = 257 + i;
    symbol < 280 ? code(symbol - 256, 7) : code(0xC0 + symbol - 280, 8);
    put(length - base[i], extra[i]);
    code(distance == 1 ? 0 : 2, 5);
  }
  // One row of filtered bytes. A repeat may look back at the filter byte, but not into the row before.
  void row(const uint8_t* f, size_t n) {
    for (size_t i = 0; i < n;) {
      size_t best = 0;
      int distance = 0;
      for (int d = 1; d <= 3; d += 2) {
        if (i < (size_t)d) continue;
        size_t run = 0;
        while (i + run < n && run < 258 && f[i + run] == f[i + run - d]) run++;
        if (run > best) best = run, distance = d;
      }
      if (best >= 3) repeat((int)best, distance), i += best;
      else literal(f[i++]);
    }
  }
};
}  // namespace

bool pngWrite(const uint16_t* pixels, int width, int height, PngSink sink, void* user) {
  if (!pixels || width < 1 || height < 1 || width > 4000 || height > 4000 || !sink) return false;
  size_t n = 1 + (size_t)width * 3;
  uint8_t* mem = (uint8_t*)malloc(3 * n + CHUNK);  // on the heap: this runs on a small stack
  if (!mem) return false;
  uint8_t *now = mem, *before = mem + n, *filtered = mem + 2 * n;
  Out out = {sink, user, 0};
  static const uint8_t signature[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
  out.put(signature, 8);

  uint8_t header[13];
  be32(header, width), be32(header + 4, height);
  header[8] = 8, header[9] = 2, header[10] = header[11] = header[12] = 0;  // 8 bits, RGB, no interlace
  out.start(13, "IHDR");
  out.data(header, 13);
  out.end();

  Deflate z(&out, mem + 3 * n);
  z.byte(0x78), z.byte(0x01);  // zlib: deflate, fastest
  z.put(1, 1), z.put(1, 2);    // one block, the last, with the fixed codes
  uint32_t a = 1, b = 0;       // Adler-32 of the filtered bytes
  for (int y = 0; y < height; y++) {
    uint8_t* p = now + 1;
    const uint16_t* in = pixels + (size_t)y * width;
    for (int x = 0; x < width; x++) {
      uint16_t v = in[x];
      *p++ = ((v >> 11) * 255 + 15) / 31;
      *p++ = (((v >> 5) & 63) * 255 + 31) / 63;
      *p++ = ((v & 31) * 255 + 15) / 31;
    }
    filtered[0] = y ? 2 : 0;  // "up": what this row has over the one above, which is nothing where the screen is flat
    for (size_t i = 1; i < n; i++) filtered[i] = y ? (uint8_t)(now[i] - before[i]) : now[i];
    for (size_t i = 0; i < n; i++) a = (a + filtered[i]) % 65521, b = (b + a) % 65521;
    z.row(filtered, n);
    uint8_t* swap = now;
    now = before, before = swap;
  }
  z.code(0, 7);  // end of the block
  if (z.have) z.byte(z.bits & 255);
  uint8_t adler[4];
  be32(adler, b << 16 | a);
  for (uint8_t v : adler) z.byte(v);
  z.flush();
  free(mem);
  out.start(0, "IEND");
  out.end();
  return true;
}

void PngCheck::feed(const uint8_t* data, size_t length) {
  static const uint8_t signature[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
  for (size_t i = 0; i < length && !bad_;) {
    if (ended_) {  // nothing may follow IEND
      bad_ = true;
      return;
    }
    switch (state_) {
      case SIGNATURE:
        if (data[i++] != signature[at_]) bad_ = true;
        if (++at_ == 8) at_ = 0, state_ = CHUNK_START;
        break;
      case CHUNK_START:
      case HEAD:
        head_[at_++] = data[i++];
        state_ = HEAD;
        if (at_ == 8) {
          left_ = (uint32_t)head_[0] << 24 | head_[1] << 16 | head_[2] << 8 | head_[3];
          crc_ = crcUpdate(0xFFFFFFFF, head_ + 4, 4);
          end_ = !memcmp(head_ + 4, "IEND", 4);
          at_ = 0;
          state_ = left_ ? BODY : SUM;
        }
        break;
      case BODY: {
        size_t take = length - i < left_ ? length - i : left_;
        crc_ = crcUpdate(crc_, data + i, take);
        i += take, left_ -= (uint32_t)take;
        if (!left_) state_ = SUM;
        break;
      }
      case SUM:
        sum_[at_++] = data[i++];
        if (at_ == 4) {
          uint32_t want = (uint32_t)sum_[0] << 24 | sum_[1] << 16 | sum_[2] << 8 | sum_[3];
          if (want != ~crc_) bad_ = true;
          ended_ = end_;
          at_ = 0;
          state_ = CHUNK_START;
        }
        break;
    }
  }
}
