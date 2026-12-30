// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Owly's design system: colours, widgets, list rows, icons and the mascot.
//
// The rules every screen follows:
//   1. One screen answers one question within a second.
//   2. Touch targets are at least 44 px.
//   3. One brand colour. The accent means "look here"; everything else is neutral, but for the apps'
//      icons, which have a colour each. Green is kept for charging, answering a call, and a yes.
//   4. Destructive things need a hold; saying no is one tap.
//   5. Every touch answers at once.
//   6. Back is always in the same place.
#pragma once
#include <Arduino.h>
#include <lvgl.h>

#include "core/look/theme.h"
#include "ui/kit/dots.h"
#include "ui/kit/draw.h"
#include "ui/kit/icons.h"
#include "ui/kit/owl_drawing.h"
#include "ui/kit/paper.h"
#include "ui/kit/rows.h"

// ---- the grid ----
// The screen's grid, on a 320x240 panel. Everything keeps clear of the edges by the same amounts.
const int MARGIN = 8;              // between the edge of the screen and anything you can press
const int BOTTOM = 240 - MARGIN;   // no key reaches below this
const int KEY_H = 44;              // a screen's main button, a comfortable target

void applyTheme();  // the chosen theme's colours, for our own drawing and the library's

// A word in the chosen language, for text put together from parts (the screens translate whole words themselves).
String T(const char* english);

// ---- widgets ----
lv_obj_t* box(lv_obj_t* parent, int x, int y, int w, int h, uint32_t colour, int radius);
lv_obj_t* label(lv_obj_t* parent, const String& s, const lv_font_t* font, uint32_t colour, int x, int y,
                int width = 0);  // with a width: one line, cut with dots
void pressable(lv_obj_t* o, lv_event_cb_t clicked, intptr_t data = 0);
void holdable(lv_obj_t* o, lv_event_cb_t held, intptr_t data = 0);  // needs a deliberate hold
lv_obj_t* button(lv_obj_t* parent, const String& s, int x, int y, int w, int h, uint32_t fill, uint32_t ink);

// The top-left back arrow and title that every screen has, for the panels drawn over a screen.
lv_obj_t* backBar(lv_obj_t* parent, const String& title, lv_event_cb_t back, int y = 0);

// A row of tabs along the bottom of the screen, under the thumb.
int textWidth(const char* s, const lv_font_t* font);  // of its first line, in pixels
void bottomTabs(lv_obj_t* screen, const char* const* names, int count, int selected, lv_event_cb_t tapped);

// Destructive actions: the first tap asks "sure?", a second tap within 3 seconds does it.
lv_obj_t* confirmButton(lv_obj_t* parent, const String& s, const String& sure, int x, int y, int w, int h,
                        lv_event_cb_t confirmed, intptr_t data = 0);

// Four bars that dance while something is playing.
lv_obj_t* equalizer(lv_obj_t* parent, int x, int y, int w, int h, uint32_t colour, bool moving);

// A label that can be told something else later. Saying what it already says costs nothing, so a page can go
// through all its words on any news and only the ones that differ are drawn.
struct Words {
  lv_obj_t* label = nullptr;
  const lv_font_t* font = nullptr;
  String said;
  void on(lv_obj_t* made, const lv_font_t* f, const String& s) { label = made, font = f, said = s; }
  bool say(const String& s);  // true when it is new
};
lv_obj_t* marquee(lv_obj_t* label);  // scroll it if it does not fit

// Four bars for a Bluetooth signal in dBm: 17 x 11.
void signalBars(lv_obj_t* parent, int x, int y, int rssi);
