// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "ui/emoji.h"
#include "ui/fonts.h"

#include <new>
#include <string.h>

// Placed here by the build (board_build.embed_files): "EMJ1", the count and the size, the code points,
// then the pictures: 16-bit colour followed by 8-bit transparency.
extern const uint8_t EMOJI_BIN[] asm("_binary_assets_emoji_bin_start");

static int count = 0, size = 0, block = 0;
static const uint8_t* codes = nullptr;   // count code points of 4 bytes, as they are in the file
static const uint8_t* pictures = nullptr;
static lv_image_dsc_t* images = nullptr;
static lv_font_t* imgFont = nullptr;
static uint8_t* shown = nullptr;  // the order the keypad offers them in

static uint32_t codeAt(int i) {
  uint32_t c;
  memcpy(&c, codes + 4 * i, 4);
  return c;
}
static int find(uint32_t cp) {
  int lo = 0, hi = count - 1;
  while (lo <= hi) {
    int mid = (lo + hi) / 2;
    uint32_t c = codeAt(mid);
    if (c == cp) return mid;
    if (c < cp) lo = mid + 1;
    else hi = mid - 1;
  }
  return -1;
}

static const void* pictureFor(const lv_font_t*, uint32_t cp, uint32_t, int32_t* offsetY, void*) {
  int i = find(cp);
  if (i < 0) return nullptr;
  *offsetY = -4;  // sits on the line like a letter
  return &images[i];
}

void emojiBegin() {
  if (imgFont || memcmp(EMOJI_BIN, "EMJ1", 4)) return;
  uint16_t n, px;
  memcpy(&n, EMOJI_BIN + 4, 2);
  memcpy(&px, EMOJI_BIN + 6, 2);
  if (!n || n > 255 || px < 8 || px > 48) return;
  size = px, block = px * px * 3;
  codes = EMOJI_BIN + 8;
  pictures = codes + 4 * n;
  images = new (std::nothrow) lv_image_dsc_t[n]();
  if (!images) return;
  for (int i = 0; i < n; i++) {
    images[i].header.magic = LV_IMAGE_HEADER_MAGIC;
    images[i].header.cf = LV_COLOR_FORMAT_RGB565A8;
    images[i].header.w = images[i].header.h = size;
    images[i].header.stride = size * 2;
    images[i].data_size = block;
    images[i].data = pictures + (size_t)i * block;
  }
  count = n;
  shown = new (std::nothrow) uint8_t[n];
  if (shown) {  // faces first, then the other pictures, then the older symbols
    int at = 0;
    for (int group = 0; group < 3; group++)
      for (int i = 0; i < n && at < n; i++) {
        uint32_t c = codeAt(i);
        int g = c >= 0x1F600 && c <= 0x1F64F ? 0 : c >= 0x1F000 ? 1 : 2;
        if (g == group) shown[at++] = i;
      }
  }
  imgFont = lv_imgfont_create(size, pictureFor, nullptr);
  if (imgFont) fontsAppend(imgFont);
}

bool emojiKnown(uint32_t cp) { return count && cp >= 0x203C && find(cp) >= 0; }
int emojiCount() { return count; }
uint32_t emojiAt(int i) { return i >= 0 && i < count ? codeAt(shown ? shown[i] : i) : 0; }

bool hasEmoji(const char* s) {
  if (!count) return false;
  for (const uint8_t* p = (const uint8_t*)s; *p;) {
    if (*p < 0xE2) {  // letters, digits and most accents: nothing that is a picture
      p++;
      continue;
    }
    int n = (*p & 0xF0) == 0xE0 ? 3 : (*p & 0xF8) == 0xF0 ? 4 : 1;
    uint32_t cp = n == 1 ? 0 : *p & (0x7F >> n);
    int k = 1;
    for (; k < n && p[k]; k++) cp = cp << 6 | (p[k] & 0x3F);
    if (k == n && emojiKnown(cp)) return true;
    p += k;
  }
  return false;
}

const lv_font_t* withEmoji(const lv_font_t* base) { return base; }  // the pictures are the end of every font's chain

void emojiEncode(uint32_t cp, char* out) {
  if (cp < 0x800) out[0] = 0xC0 | cp >> 6, out[1] = 0x80 | (cp & 0x3F), out[2] = 0;
  else if (cp < 0x10000) out[0] = 0xE0 | cp >> 12, out[1] = 0x80 | (cp >> 6 & 0x3F), out[2] = 0x80 | (cp & 0x3F), out[3] = 0;
  else out[0] = 0xF0 | cp >> 18, out[1] = 0x80 | (cp >> 12 & 0x3F), out[2] = 0x80 | (cp >> 6 & 0x3F), out[3] = 0x80 | (cp & 0x3F), out[4] = 0;
}
