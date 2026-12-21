// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <Arduino.h>

// Choices made on the Settings screen, kept across restarts. Each is an index into a list.
struct Settings {
  uint8_t theme = 0;   // auto, dark, light
  uint8_t sound = 2;   // off, low, mid, high
  uint8_t buzz = 2;    // off, low, high
  uint8_t lights = 1;  // off, low, high
  uint8_t bright = 1;  // 4 steps
  uint8_t sleep = 1;   // 10s, 20s, 1m, 5m
  bool quiet = false;  // only urgent things make noise
  bool hide = false;   // show who wrote, not what, until you open it
  uint8_t power = 1;   // full, auto, saver, max
  uint8_t glow = 0;    // side lights while the screen is on: auto (not when saving), on, off
  uint8_t skin = 2;    // colour theme (see ui_kit.cpp); a new Owly is Ocean
  uint8_t dock[3] = {0, 1, 8};  // the three apps on Home (see apps/home.cpp)
  // New choices go at the end: what was saved before them is then still read.
  uint8_t wall = 1;       // wallpaper on Home and Apps (see wallpaper.h)
  uint8_t saver = 5;      // screensaver (see saver.h), 0 = off; a new Owly shows Night owl
  bool saverAlways = false;  // keep it on battery too, instead of switching the screen off
  bool hour12 = true;        // 9:41 PM rather than 21:41
  uint8_t alarmVolume = 1;   // low, medium, high; alarms ring whatever the other volume says
  uint8_t ringtone = 0;      // see fx.cpp
  bool gentle = true;        // alarms start quietly and grow
  uint8_t currency = 0;      // for Money: 0 = by time zone
  bool manualTime = false;   // date and time set on Owly; nothing else changes them
  bool owlSounds = true;     // hoots when you play with it
  bool homeClock = false;    // a clock dial on Home instead of the owl
  bool welcomed = false;     // setup has been finished or skipped
  char owner[17] = "";       // what you want to be called
  char pet[11] = "";         // what the owl is called; empty: a name of its own (see friend_card.h)
  bool meet = false;         // say hello to other Owlys nearby
  uint8_t wear = 1;          // what the owl has on (see pet_rules.h)
  char startup[41] = "";     // a script that runs by itself (see script.h)
};

extern Settings cfg;
void settingsLoad();
void settingsSave();
const char* petName();
void petNameShow(const char* name);  // tests and pictures: show another name until restart
uint8_t unitId();  // a number fixed to this unit

// Battery saver: 0 = off, 1 = saver, 2 = maximum. "Auto" follows the battery.
int saving();
uint8_t screenBrightness();
uint32_t screenTimeoutMs();
