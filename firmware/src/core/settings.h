// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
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
  uint8_t lang = 0;          // the language of the screens (see core/lang.h)
  uint8_t keypad = 0;        // 0 standard (QWERTY), 1 large keys in ABC order
  bool vibes = true;         // while music plays the side lights dance and the owl listens
  bool beatMic = false;      // and the lights follow the beat the microphone hears: off until you say so
  uint8_t bedtime = 2;       // when the owl goes to sleep: 9 PM, 10, 11, midnight, 1 AM (see owl_mind.h)
  uint8_t owlSleep = 2;      // and for how long: 5 to 10 hours
  bool fahrenheit = false;   // the weather in °F and mph
  bool musicLog = true;      // count what plays for the Top tracks card: kept on Owly only, can be cleared
  uint8_t torch[3] = {255, 228, 206};  // the torch: its red, green and blue
  uint8_t torchLevel = 60;              // 1 to 100
  uint8_t appsLook = 0;                 // the Apps screen: 0 = a grid with folders, 1 = bubbles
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
