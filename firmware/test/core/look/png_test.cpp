// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/look/png.h"

#include <string.h>

#include <vector>

#include "test/check.h"

static void pngPiece(const uint8_t* p, size_t n, void* user) { ((std::vector<uint8_t>*)user)->insert(((std::vector<uint8_t>*)user)->end(), p, p + n); }

static uint32_t pngCrc(const uint8_t* p, size_t n) {
  uint32_t c = 0xFFFFFFFF;
  for (size_t i = 0; i < n; i++) {
    c ^= p[i];
    for (int k = 0; k < 8; k++) c = c & 1 ? (c >> 1) ^ 0xEDB88320 : c >> 1;
  }
  return ~c;
}

static uint32_t pngBe(const uint8_t* p) { return p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }

// Inflate for the fixed codes (and stored blocks), the only kinds the writer makes.
static bool pngInflate(const uint8_t* z, size_t n, std::vector<uint8_t>& out) {
  size_t at = 0;
  int bit = 0;
  auto get = [&](int count) {  // least significant bit first
    uint32_t v = 0;
    for (int i = 0; i < count; i++) {
      if (at >= n) return (uint32_t)0xFFFFFFFF;
      v |= (uint32_t)(z[at] >> bit & 1) << i;
      if (++bit == 8) bit = 0, at++;
    }
    return v;
  };
  static const int base[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
  static const int extra[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
  static const int dbase[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
  static const int dextra[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
  for (bool last = false; !last;) {
    last = get(1) == 1;
    uint32_t kind = get(2);
    if (kind == 0) {
      if (bit) at++, bit = 0;
      if (at + 4 > n) return false;
      size_t len = z[at] | z[at + 1] << 8;
      if ((len ^ 0xFFFF) != (size_t)(z[at + 2] | z[at + 3] << 8) || at + 4 + len > n) return false;
      out.insert(out.end(), z + at + 4, z + at + 4 + len);
      at += 4 + len;
      continue;
    }
    if (kind != 1) return false;
    for (;;) {
      uint32_t v = 0;
      for (int i = 0; i < 7; i++) v = v << 1 | get(1);
      int symbol;
      if (v <= 23) symbol = 256 + v;
      else {
        v = v << 1 | get(1);
        if (v >= 48 && v <= 191) symbol = v - 48;
        else if (v >= 192 && v <= 199) symbol = 280 + v - 192;
        else v = v << 1 | get(1), symbol = 144 + v - 400;
      }
      if (symbol < 256) {
        out.push_back((uint8_t)symbol);
      } else if (symbol == 256) {
        break;
      } else {
        if (symbol > 285) return false;
        int i = symbol - 257, length = base[i] + (int)get(extra[i]);
        uint32_t d = 0;
        for (int k = 0; k < 5; k++) d = d << 1 | get(1);
        if (d > 29) return false;
        size_t distance = dbase[d] + get(dextra[d]);
        if (distance > out.size()) return false;
        for (int k = 0; k < length; k++) out.push_back(out[out.size() - distance]);
      }
      if (at > n) return false;
    }
  }
  if (bit) at++;
  return at + 4 == n;  // what is left is the Adler sum
}

// Reads a PNG back the way a viewer would: chunks and their checksums, the deflate stream, the Adler
// sum and the "up" filter.
static bool pngRead(const std::vector<uint8_t>& f, int w, int h, std::vector<uint8_t>& rgb, size_t* packed = nullptr) {
  static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
  if (f.size() < 8 || memcmp(f.data(), sig, 8)) return false;
  std::vector<uint8_t> z;
  bool header = false, end = false;
  for (size_t at = 8; at + 12 <= f.size();) {
    uint32_t n = pngBe(&f[at]);
    if (at + 12 + n > f.size() || pngCrc(&f[at + 4], 4 + n) != pngBe(&f[at + 8 + n])) return false;
    if (!memcmp(&f[at + 4], "IHDR", 4)) header = n == 13 && (int)pngBe(&f[at + 8]) == w && (int)pngBe(&f[at + 12]) == h && f[at + 16] == 8 && f[at + 17] == 2;
    if (!memcmp(&f[at + 4], "IDAT", 4)) z.insert(z.end(), f.begin() + at + 8, f.begin() + at + 8 + n);
    if (!memcmp(&f[at + 4], "IEND", 4)) end = at + 12 == f.size();
    at += 12 + n;
  }
  if (!header || !end || z.size() < 6 || z[0] != 0x78) return false;
  if (packed) *packed = z.size();
  std::vector<uint8_t> raw;
  if (!pngInflate(z.data() + 2, z.size() - 2, raw)) return false;
  uint32_t a = 1, b = 0;
  for (uint8_t v : raw) a = (a + v) % 65521, b = (b + a) % 65521;
  if (pngBe(&z[z.size() - 4]) != (b << 16 | a) || raw.size() != (size_t)h * (1 + w * 3)) return false;
  rgb.assign((size_t)w * h * 3, 0);
  for (int y = 0; y < h; y++) {
    uint8_t filter = raw[y * (1 + w * 3)];
    if (filter > 2 || (y == 0 && filter == 2)) return false;
    for (int i = 0; i < w * 3; i++)
      rgb[y * w * 3 + i] = raw[y * (1 + w * 3) + 1 + i] + (filter == 2 ? rgb[(y - 1) * w * 3 + i] : 0);
  }
  return true;
}

TEST(screenshotPng) {
  const int sizes[][2] = {{1, 1}, {3, 2}, {320, 240}, {17, 500}, {4000, 3}};  // from a pixel to the widest row
  for (auto& s : sizes) {
    int w = s[0], h = s[1];
    std::vector<uint16_t> px(w * h);
    for (int i = 0; i < w * h; i++) px[i] = (uint16_t)(i * 2654435761u >> 7);
    std::vector<uint8_t> file, rgb;
    CHECK(pngWrite(px.data(), w, h, pngPiece, &file));
    CHECK(pngRead(file, w, h, rgb));
    bool same = rgb.size() == (size_t)w * h * 3;
    for (int i = 0; same && i < w * h; i++) {  // the same 5 and 6 bit colours, widened to 8
      uint16_t v = px[i];
      same = rgb[i * 3] == ((v >> 11) * 255 + 15) / 31 && rgb[i * 3 + 1] == (((v >> 5) & 63) * 255 + 31) / 63 &&
             rgb[i * 3 + 2] == ((v & 31) * 255 + 15) / 31;
    }
    CHECK(same);
  }
  {  // a screen of flat colour with a bar and some text-like specks packs small, and reads back the same
    std::vector<uint16_t> px(320 * 240, 0x0841);
    for (int y = 40; y < 80; y++)
      for (int x = 20; x < 300; x++) px[y * 320 + x] = 0x04BF;
    for (int i = 0; i < 400; i++) px[(100 + i / 20) * 320 + 30 + i * 7 % 250] = 0xFFFF;
    std::vector<uint8_t> file, rgb;
    size_t packed = 0;
    CHECK(pngWrite(px.data(), 320, 240, pngPiece, &file) && pngRead(file, 320, 240, rgb, &packed));
    CHECK(file.size() < 8000);
    bool same = true;
    for (int i = 0; same && i < 320 * 240; i++) same = rgb[i * 3] == ((px[i] >> 11) * 255 + 15) / 31;
    CHECK(same);
  }
  {  // the checker that watches the card's copy: whole, in odd pieces, flipped, cut short, with a tail
    std::vector<uint16_t> px(64 * 48);
    for (size_t i = 0; i < px.size(); i++) px[i] = (uint16_t)(i * 2654435761u >> 9);
    std::vector<uint8_t> file;
    pngWrite(px.data(), 64, 48, pngPiece, &file);
    auto feedBy = [](const std::vector<uint8_t>& f, size_t step) {
      PngCheck c;
      for (size_t i = 0; i < f.size(); i += step) c.feed(&f[i], f.size() - i < step ? f.size() - i : step);
      return c.ok();
    };
    CHECK(feedBy(file, file.size()) && feedBy(file, 1) && feedBy(file, 7) && feedBy(file, 512));
    std::vector<uint8_t> flipped = file;
    flipped[file.size() / 2] ^= 0x10;
    CHECK(!feedBy(flipped, 512) && !feedBy(flipped, 1));
    CHECK(!feedBy(std::vector<uint8_t>(file.begin(), file.end() - 1), 512));  // cut short
    std::vector<uint8_t> longer = file;
    longer.push_back(0);
    CHECK(!feedBy(longer, 512));  // something after IEND
    CHECK(!feedBy(std::vector<uint8_t>(), 1) && !feedBy(std::vector<uint8_t>(file.begin(), file.begin() + 8), 8));
  }
  std::vector<uint8_t> none;
  uint16_t one = 0;
  CHECK(!pngWrite(nullptr, 4, 4, pngPiece, &none) && !pngWrite(&one, 0, 4, pngPiece, &none) &&
        !pngWrite(&one, 4, 0, pngPiece, &none) && !pngWrite(&one, 5000, 5, pngPiece, &none) && none.empty());
  uint16_t white[4] = {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF}, black[4] = {};
  std::vector<uint8_t> f, rgb;
  pngWrite(white, 2, 2, pngPiece, &f);
  CHECK(pngRead(f, 2, 2, rgb) && rgb[0] == 255 && rgb[11] == 255);  // white stays white
  f.clear();
  pngWrite(black, 2, 2, pngPiece, &f);
  CHECK(pngRead(f, 2, 2, rgb) && rgb[0] == 0 && rgb[11] == 0);
  f[f.size() - 20] ^= 1;  // a flipped bit is noticed
  CHECK(!pngRead(f, 2, 2, rgb));
}
