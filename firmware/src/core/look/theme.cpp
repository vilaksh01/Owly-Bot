// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/look/theme.h"

#include <time.h>

#include "core/settings.h"
#include "core/state.h"

// A theme is an accent plus, for each appearance it supports, the surfaces behind it.
struct Surfaces {
  uint32_t bg, card, raised, text, dim, hero, heroInk;
};
struct Theme {
  const char* name;
  uint32_t accent;
  Surfaces dark, light;
  uint8_t only;  // 0 follows Appearance, 1 always dark, 2 always light
};
static const Surfaces NIGHT_ = {0x000000, 0x1B1B1F, 0x2E2E34, 0xFFFFFF, 0x9C9CA6, 0xFFFFFF, 0x111114};
static const Surfaces DAY_ = {0xECECF0, 0xFFFFFF, 0xDCDCE3, 0x111114, 0x62626C, 0xFFFFFF, 0x111114};
static const Theme THEMES[] = {
    {"Signal", 0xF0342B, NIGHT_, DAY_, 0},
    {"Tangerine", 0xFF7A1A, NIGHT_, DAY_, 0},
    {"Ocean", 0x1E8BFF, NIGHT_, DAY_, 0},
    {"Violet", 0x8B5CF6, NIGHT_, DAY_, 0},
    {"Cyberpunk", 0xFF2A90,
     {0x07050F, 0x18122C, 0x2C2152, 0xF2EEFF, 0x8F86C8, 0x140F28, 0x35F2F7}, {}, 1},
    {"Retro", 0xC4501A, {},
     {0xEADBB8, 0xF7EDD3, 0xDCC89C, 0x2E2216, 0x7A684C, 0xFFF7E2, 0x2E2216}, 2},
    {"Terminal", 0x2BE35A,
     {0x000500, 0x06190B, 0x0F3317, 0xC9FFD4, 0x5FA873, 0x041407, 0xC9FFD4}, {}, 1},
    {"E-paper", 0x1A1917, {},
     {0xECEAE2, 0xDFDCD2, 0xCCC9BF, 0x141311, 0x4A4842, 0xF6F4EE, 0x141311}, 2},
    // After these, the saved choice is a place in this list: only add at the end.
    {"Forest", 0x4CC38A,
     {0x060D09, 0x101B15, 0x1E2F25, 0xE8F3EC, 0x86A08F, 0x0E2217, 0xBFEBD3}, {}, 1},
    {"Sunset", 0xFF7A59,
     {0x140B10, 0x24141B, 0x3A222B, 0xFFEFE6, 0xC59A94, 0x2A1620, 0xFFB38A}, {}, 1},
    {"Sakura", 0xE0457B, {},
     {0xFBEFF1, 0xFFFFFF, 0xF3D9DE, 0x2B1B20, 0x8A6A72, 0xFFFFFF, 0x2B1B20}, 2},
};
static const char* const PAPER_THEME = "E-paper";

int themeCount() { return sizeof(THEMES) / sizeof(*THEMES); }
bool themeIsPaper(int i) { return !strcmp(THEMES[i % themeCount()].name, PAPER_THEME); }
bool paperTheme() { return themeIsPaper(cfg.skin); }
bool themeFixed() { return THEMES[cfg.skin % themeCount()].only; }

const char* themeName(int i) { return THEMES[i % themeCount()].name; }
uint32_t themeAccent(int i) { return THEMES[i % themeCount()].accent; }

uint32_t SIGNAL = 0xF0342B, HERO = 0xFFFFFF, HERO_INK = 0x111114;
static Palette current = {0x000000, 0x1B1B1F, 0x2E2E34, 0xFFFFFF, 0x9C9CA6, 0xF0342B, 0xFFFFFF, 0xFFFFFF, 0xF0342B};
const Palette* pal = &current;
static bool isDark = true;

bool darkTheme() { return isDark; }

static bool wantsDark() {
  if (cfg.theme == 1) return true;
  if (cfg.theme == 2) return false;
  if (!st.clockSet) return true;
  time_t now = time(nullptr);
  struct tm t;
  localtime_r(&now, &t);
  return t.tm_hour < 7 || t.tm_hour >= 19;
}

static bool dark(const Theme& theme) { return theme.only == 1 || (theme.only == 0 && wantsDark()); }
bool themeStale() {
  const Theme& theme = THEMES[cfg.skin % themeCount()];
  return dark(theme) != isDark || theme.accent != SIGNAL;
}

void themeChoose() {
  const Theme& theme = THEMES[cfg.skin % themeCount()];
  isDark = dark(theme);
  const Surfaces& s = isDark ? theme.dark : theme.light;
  SIGNAL = theme.accent;
  HERO = s.hero;
  HERO_INK = s.heroInk;
  //        ok: fine or finished   info: working    warn: waiting on you
  current = {s.bg, s.card, s.raised, s.text, s.dim, theme.accent, s.text, s.text, theme.accent};
}
