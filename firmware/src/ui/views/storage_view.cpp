// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "ui/views/storage_view.h"

#include "core/look/usage_bar.h"
#include "hal/volumes.h"
#include "ui/fonts.h"
#include "ui/ui_kit.h"

// One accent and neutrals, so it reads in every theme and on paper: the biggest part is the accent.
static uint32_t halfway(uint32_t a, uint32_t b) {
  return ((a >> 1 & 0x7F7F7F) + (b >> 1 & 0x7F7F7F)) & 0xFFFFFF;
}
static uint32_t shade(int i) {
  const uint32_t s[] = {SIGNAL, pal->text, pal->dim, halfway(pal->dim, pal->raised)};
  return s[i < 4 ? i : 3];
}

static void key(lv_obj_t* c, int x, int y, uint32_t colour, const char* name, const String& size) {
  const int column = 140;
  box(c, x, y + 4, 8, 8, colour, 4);
  label(c, name, &owlyFont12, pal->text, x + 14, y, column - 14 - 52);
  label(c, size, &owlyFont12, pal->dim, x + column - 8 - textWidth(size.c_str(), &owlyFont12), y);
}

static void volumeCard_(lv_obj_t* list, Icon icon, const char* title, const String& detail, const Volume& v,
                        lv_event_cb_t opened, const char* note) {
  int rows = (v.count + 2) / 2;  // the parts and what is free, two to a row
  lv_obj_t* c = card(list, v.present ? 76 + rows * 18 + (note ? 16 : 6) : 56);
  iconTile(c, 10, 10, 36, v.present ? SIGNAL : pal->raised, icon);
  label(c, title, &owlyFont16, pal->text, 58, 8, 232);
  label(c, detail, &owlyFont12, pal->dim, 58, 30, 232);
  if (!v.present) return;

  const int x = 12, w = 280;
  lv_obj_t* track = box(c, x, 56, w, 10, pal->raised, 5);
  lv_obj_set_style_clip_corner(track, true, 0);
  uint64_t bytes[5] = {};
  int width[5] = {};
  for (int i = 0; i < v.count; i++) bytes[i] = v.parts[i].bytes;
  barWidths(bytes, v.count, v.total, w, width);
  for (int i = 0, at = 0; i < v.count; i++) {
    if (width[i]) box(track, at, 0, width[i] - (i + 1 < v.count && width[i] > 4 ? 1 : 0), 10, shade(i), 0);
    at += width[i];
  }
  for (int i = 0; i <= v.count; i++) {
    int px = 12 + (i % 2) * 144, py = 74 + (i / 2) * 18;
    if (i < v.count) key(c, px, py, shade(i), v.parts[i].name, sizeLabel(v.parts[i].bytes, v.binary));
    else key(c, px, py, pal->raised, "Free", sizeLabel(v.freeBytes(), v.binary));
  }
  if (note) label(c, note, &owlyFont12, pal->dim, 12, 76 + rows * 18, 280);
  if (opened) pressable(c, opened);
}

void storageCards(lv_obj_t* list, lv_event_cb_t openInside, lv_event_cb_t openCard) {
  Volume in = volumeInside();
  volumeCard_(list, Icon::Owl, "Internal storage", sizeLabel(in.used, true) + " of " + sizeLabel(in.total, true) + " used", in,
              openInside, "Only Owly changes this");
  Volume sd = volumeCard();
  if (sd.present)
    volumeCard_(list, Icon::Card, "SD card", sizeLabel(sd.used) + " of " + sizeLabel(sd.total) + " used", sd, openCard,
                nullptr);
  else
    volumeCard_(list, Icon::Card, "SD card", "No SD card", sd, nullptr, nullptr);
}
