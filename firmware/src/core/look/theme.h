// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The colour themes. Data and rules only: ui/ draws with them, and the lights, the web page and notices use the accent.
#pragma once
#include <Arduino.h>

struct Palette {
  uint32_t bg, card, raised, text, dim, accent, ok, info, warn;
};
extern const Palette* pal;
const uint32_t GO_GREEN = 0x32D74B;  // charging, "answer" and yes

const uint32_t PAPER = 0xFFFFFF, INK = 0x111114, GREY = 0x6B6B74;
const uint32_t APP_DISC = 0xF4F4F6;  // app icons on dark e-paper; INK on light. The others have their own (ui/app_art.h)
// The chosen theme's colours. SIGNAL is the accent: headlines, icons, the dots on the owl.
extern uint32_t SIGNAL, HERO, HERO_INK;

int themeCount();
const char* themeName(int i);
uint32_t themeAccent(int i);

void themeChoose();  // sets the colours above from the settings and the time of day
bool themeStale();   // evening has come, or another theme was chosen, since they were last set
bool darkTheme();
bool paperTheme();   // e-paper: everything is mapped to sixteen shades on its way to the panel
bool themeIsPaper(int i);
bool themeFixed();   // always dark or always light, whatever Appearance says
