// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/text/plain_text.h"
#include "core/state.h"
#include "hal/canvas.h"
#include "ui/app_icons.h"

#include <Arduino.h>

#include "core/store.h"
#include "ui/app_art.h"
#include "ui/ui_kit.h"

namespace {

const int PIXELS = APP_ICON_SIZE * APP_ICON_SIZE;
const size_t MAX_FILE = 64 * 1024;  // of a .png
const uint32_t MAX_SIDE = 256;      // of its picture: decoding cost grows with the area
const int HEADER_LINES = 8, LINE_LENGTH = 80;

struct Face {
  bool read;       // the files have been looked at
  bool picture;    // `pixels` holds one
  Icon icon;
  int32_t colour;  // of the disc; -1 = the theme's
  uint8_t* pixels;  // RGB565 then 8 bits of alpha, in PSRAM, allocated once
  lv_image_dsc_t image;
};
Face faces[APP_ICON_SLOTS];

void readHeader(const String& path, Face& face) {
  File f = disk().open(path);
  if (!f) return;
  char line[LINE_LENGTH + 1];
  for (int n = 0; n < HEADER_LINES && f.available(); n++) {
    size_t length = f.readBytesUntil('\n', line, LINE_LENGTH);
    line[length] = 0;
    if (strncmp(line, "--", 2) != 0) break;  // the header is the comments at the very top
    String text = line + 2;
    text.trim();
    if (text.startsWith("icon:")) {
      String name = text.substring(5);
      name.trim();
      iconByName(name.c_str(), face.icon);
    } else if (text.startsWith("colour:") || text.startsWith("color:")) {
      int hash = text.indexOf('#');
      if (hash < 0) continue;
      char* end = nullptr;
      String digits = text.substring(hash + 1, hash + 7);
      uint32_t value = strtoul(digits.c_str(), &end, 16);
      if (digits.length() == 6 && end && !*end) face.colour = (int32_t)value;
    }
  }
  f.close();
}

// True if the bytes are a PNG no larger than we are prepared to decode.
bool acceptablePng(const uint8_t* data, size_t length) {
  static const uint8_t SIGNATURE[] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
  if (length < 24 || memcmp(data, SIGNATURE, sizeof(SIGNATURE)) != 0) return false;
  auto bigEndian = [&](int at) {
    return (uint32_t)data[at] << 24 | (uint32_t)data[at + 1] << 16 | (uint32_t)data[at + 2] << 8 | data[at + 3];
  };
  uint32_t w = bigEndian(16), h = bigEndian(20);
  return w > 0 && h > 0 && w <= MAX_SIDE && h <= MAX_SIDE;
}

// Decodes the picture over the disc colour and cuts it into a circle with a soft edge.
bool decode(const uint8_t* data, size_t length, uint32_t disc, uint8_t* out) {
  Canvas canvas;
  canvas.setPsram(true);
  canvas.setColorDepth(16);
  if (!canvas.createSprite(APP_ICON_SIZE, APP_ICON_SIZE)) return false;
  canvas.fillScreen(canvas.color888(disc >> 16, disc >> 8, disc));
  bool ok = canvas.drawPng(data, length, 0, 0, APP_ICON_SIZE, APP_ICON_SIZE, 0, 0, 0.0f, 0.0f,
                           CENTRE);  // zoom 0: fit, keeping the shape
  canvas.releasePngMemory();
  if (ok) {
    const uint16_t* from = (const uint16_t*)canvas.getBuffer();
    uint16_t* colour = (uint16_t*)out;
    uint8_t* alpha = out + PIXELS * 2;
    const float radius = APP_ICON_SIZE / 2.0f;
    for (int y = 0; y < APP_ICON_SIZE; y++)
      for (int x = 0; x < APP_ICON_SIZE; x++) {
        int i = y * APP_ICON_SIZE + x;
        float dx = x + 0.5f - radius, dy = y + 0.5f - radius;
        float inside = radius - sqrtf(dx * dx + dy * dy) + 0.5f;
        colour[i] = __builtin_bswap16(from[i]);  // the canvas keeps the screen's byte order
        alpha[i] = (uint8_t)(constrain(inside, 0.0f, 1.0f) * 255);
      }
  }
  canvas.deleteSprite();
  return ok;
}

bool readPicture(const String& path, uint32_t disc, Face& face) {
  File f = disk().open(path);
  if (!f) return false;
  size_t length = f.size();
  uint8_t* data = length && length <= MAX_FILE ? (uint8_t*)ps_malloc(length) : nullptr;
  bool ok = data && f.read(data, length) == length && acceptablePng(data, length);
  f.close();
  if (ok && !face.pixels) face.pixels = (uint8_t*)ps_malloc(PIXELS * 3);
  ok = ok && face.pixels && decode(data, length, disc, face.pixels);
  free(data);
  if (!ok) return false;
  face.image = {};
  face.image.header.magic = LV_IMAGE_HEADER_MAGIC;
  face.image.header.cf = LV_COLOR_FORMAT_RGB565A8;
  face.image.header.w = APP_ICON_SIZE;
  face.image.header.h = APP_ICON_SIZE;
  face.image.header.stride = APP_ICON_SIZE * 2;
  face.image.data_size = PIXELS * 3;
  face.image.data = face.pixels;
  lv_image_cache_drop(&face.image);
  return true;
}

void load(Face& face, const String& file, uint32_t disc) {
  face.read = true;
  face.picture = false;
  face.icon = Icon::Code;
  face.colour = -1;
  if (!storeReady()) return;
  String base = String("/owly/apps/") + file.substring(0, file.lastIndexOf('.'));
  readHeader(String("/owly/apps/") + file, face);
  uint32_t behind = face.colour >= 0 ? (uint32_t)face.colour : disc;
  if (disk().exists(base + ".png")) face.picture = readPicture(base + ".png", behind, face);
}

}  // namespace

String appAuthor(const String& path) {  // "-- by: nightjar" in the comments at the top
  File f = disk().open(path);
  if (!f) return String();
  char line[LINE_LENGTH + 1];
  String by;
  for (int n = 0; n < HEADER_LINES && f.available() && !by.length(); n++) {
    size_t length = f.readBytesUntil('\n', line, LINE_LENGTH);
    line[length] = 0;
    if (strncmp(line, "--", 2) != 0) break;
    String text = line + 2;
    text.trim();
    String head = text.substring(0, 3);
    head.toLowerCase();
    if (head == "by:") {
      by = text.substring(3);
      by.trim();
    }
  }
  f.close();
  return plain(by, 24);
}

void appIconsForget() {
  for (Face& face : faces) face.read = false;
}

void appIconTile(lv_obj_t* parent, int x, int y, int slot, const String& file, int size) {
  if (slot < 0 || slot >= APP_ICON_SLOTS) return;
  Face& face = faces[slot];
  uint32_t disc = darkTheme() ? APP_DISC : INK;
  if (!face.read) load(face, file, disc);
  if (face.picture) {
    lv_obj_t* image = lv_image_create(parent);
    lv_image_set_src(image, &face.image);
    lv_obj_set_pos(image, x, y);
    if (size != APP_ICON_SIZE) {  // smaller, for a folder
      lv_image_set_pivot(image, 0, 0);
      lv_image_set_scale(image, 256 * size / APP_ICON_SIZE);
    }
  } else if (face.colour >= 0) {
    colourTile(parent, x, y, size, (uint32_t)face.colour, face.icon);
  } else {
    appTile(parent, x, y, size, face.icon, file.c_str());
  }
}
