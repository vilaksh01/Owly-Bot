// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The colours of an app's icon. Every app has a hue of its own at the same lightness and chroma, so the icons differ
// but belong together, and what is drawn on them always reads.
#pragma once
#include <stdint.h>

struct AppTone {
  enum Kind : uint8_t {
    Vivid,  // white on the hue
    Sunny,  // dark on the hue, for yellows, which are only yellow when they are light
    Slate,  // white on a dark grey, for an object that brings its own colours
    Stone   // white on a mid grey
  };
  uint32_t disc, ink, shade, tint;  // the round; the object on it; the hue darker and paler, for its details
};

AppTone appTone(AppTone::Kind kind, float hue);
float appHue(const char* name);  // for an app that names no colour: always the same one for the same name
