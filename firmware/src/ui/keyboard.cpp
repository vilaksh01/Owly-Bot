// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include <Arduino.h>

#include "core/settings.h"
#include "hal/input.h"
#include "core/state.h"
#include "hal/fx.h"
#include "ui/emoji.h"
#include "ui/fonts.h"
#include "ui/shell.h"
#include "ui/ui_kit.h"

// A keyboard with a real cursor: tap in the text to place it, or use the circles.
static lv_obj_t *typeLayer, *typeArea;
static void (*typeDone)(const String&);

void typingClose(bool save) {
  if (!typeLayer) return;
  if (save) typeDone(lv_textarea_get_text(typeArea));
  lv_obj_delete_async(typeLayer);
  typeLayer = nullptr;
  fxTap();
  st.rebuild = true;
}

#define SHIFT_KEY LV_SYMBOL_UP
#define EMOJI_KEY "\xF0\x9F\x99\x82"  // a smiling face: the way to the emoji
static const char* const LOWER[] = {"q", "w", "e", "r", "t", "y", "u", "i", "o", "p", "\n",
                                    "a", "s", "d", "f", "g", "h", "j", "k", "l", "\n",
                                    SHIFT_KEY, "z", "x", "c", "v", "b", "n", "m", LV_SYMBOL_BACKSPACE, "\n",
                                    "123", EMOJI_KEY, "space", ".", LV_SYMBOL_OK, ""};
static const char* const UPPER[] = {"Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "\n",
                                    "A", "S", "D", "F", "G", "H", "J", "K", "L", "\n",
                                    SHIFT_KEY, "Z", "X", "C", "V", "B", "N", "M", LV_SYMBOL_BACKSPACE, "\n",
                                    "123", EMOJI_KEY, "space", ".", LV_SYMBOL_OK, ""};
static const char* const DIGITS[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
                                     "-", "/", ":", ";", "(", ")", "$", "&", "@", "\n",
                                     "#+=", ".", ",", "?", "!", "'", "\"", "_", LV_SYMBOL_BACKSPACE, "\n",
                                     "abc", "#", "space", "+", LV_SYMBOL_OK, ""};
// Large keys: fewer to a row, in ABC order, for small hands and slow ones.
static const char* const BIG_LOWER[] = {"a", "b", "c", "d", "e", "f", "g", "\n",
                                        "h", "i", "j", "k", "l", "m", "n", "\n",
                                        "o", "p", "q", "r", "s", "t", "u", "\n",
                                        "v", "w", "x", "y", "z", SHIFT_KEY, LV_SYMBOL_BACKSPACE, "\n",
                                        "123", EMOJI_KEY, "space", ".", LV_SYMBOL_OK, ""};
static const char* const BIG_UPPER[] = {"A", "B", "C", "D", "E", "F", "G", "\n",
                                        "H", "I", "J", "K", "L", "M", "N", "\n",
                                        "O", "P", "Q", "R", "S", "T", "U", "\n",
                                        "V", "W", "X", "Y", "Z", SHIFT_KEY, LV_SYMBOL_BACKSPACE, "\n",
                                        "123", EMOJI_KEY, "space", ".", LV_SYMBOL_OK, ""};
static const char* const* lowerKeys() { return cfg.keypad ? BIG_LOWER : LOWER; }
static const char* const* upperKeys() { return cfg.keypad ? BIG_UPPER : UPPER; }
static const char* const MARKS[] = {"[", "]", "{", "}", "#", "%", "^", "*", "+", "=", "\n",
                                    "_", "\\", "|", "~", "<", ">", "€", "£", "₹", "\n",
                                    "123", ".", ",", "?", "!", "'", "`", "@", LV_SYMBOL_BACKSPACE, "\n",
                                    "abc", "-", "space", "&", LV_SYMBOL_OK, ""};

// When code is being typed there is a row of what code is made of above the letters.
static const char* const CODE_ROW[] = {"(", ")", "=", "\"", "+", "-", ".", "owly.", "\n"};
static bool typingCode = false;
static const char* const* shownKeys = nullptr;  // LOWER, UPPER, DIGITS or MARKS

static void layout(lv_obj_t* keys, const char* const* letters) {
  static const char* joined[64];
  shownKeys = letters;
  bool big = cfg.keypad && (letters == BIG_LOWER || letters == BIG_UPPER);
  lv_obj_set_style_text_font(keys, withEmoji(big ? &lv_font_montserrat_32 : &owlyFont20), LV_PART_ITEMS);
  const char* const* map = letters;
  if (typingCode) {
    int n = 0;
    for (const char* key : CODE_ROW) joined[n++] = key;
    for (int i = 0; *letters[i] && n < 63; i++) joined[n++] = !strcmp(letters[i], EMOJI_KEY) ? "," : letters[i];  // code has no emoji
    joined[n] = "";
    map = joined;
  }
  lv_buttonmatrix_set_map(keys, map);
  int i = 0;
  for (const char* const* k = map; **k; k++) {
    if (!strcmp(*k, "\n")) continue;
    bool back = !strcmp(*k, LV_SYMBOL_BACKSPACE), space = !strcmp(*k, "space");
    bool wide = back || !strcmp(*k, SHIFT_KEY) || !strcmp(*k, "123") || !strcmp(*k, "abc") ||
                !strcmp(*k, "#+=") || !strcmp(*k, LV_SYMBOL_OK) || !strcmp(*k, "owly.");
    int width = space ? 10 : wide && !(big && (back || !strcmp(*k, SHIFT_KEY))) ? 3 : 2;
    int flags = back ? LV_BUTTONMATRIX_CTRL_CHECKED  // held, it repeats
                     : LV_BUTTONMATRIX_CTRL_CLICK_TRIG | LV_BUTTONMATRIX_CTRL_NO_REPEAT |
                           (wide ? LV_BUTTONMATRIX_CTRL_CHECKED : space ? 0 : LV_BUTTONMATRIX_CTRL_POPOVER);
    lv_buttonmatrix_set_button_ctrl(keys, i, (lv_buttonmatrix_ctrl_t)flags);
    lv_buttonmatrix_set_button_width(keys, i, width);
    i++;
  }
}

// Emoji, 8 to a row and 3 rows to a page.
static const int EMOJI_PER_PAGE = 24;
static int emojiPage = 0;
static char emojiKeys[EMOJI_PER_PAGE][5];
static const char* emojiMap[EMOJI_PER_PAGE + 4 + 5];
static void showEmoji(lv_obj_t* keys, int to) {
  int pages = (emojiCount() + EMOJI_PER_PAGE - 1) / EMOJI_PER_PAGE;
  if (pages < 1) return;
  emojiPage = (to + pages) % pages;
  int n = 0;
  for (int i = 0; i < EMOJI_PER_PAGE && emojiPage * EMOJI_PER_PAGE + i < emojiCount(); i++) {
    emojiEncode(emojiAt(emojiPage * EMOJI_PER_PAGE + i), emojiKeys[i]);
    emojiMap[n++] = emojiKeys[i];
    if (i % 8 == 7) emojiMap[n++] = "\n";
  }
  if (n && strcmp(emojiMap[n - 1], "\n")) emojiMap[n++] = "\n";
  for (const char* k : {"abc", LV_SYMBOL_LEFT, LV_SYMBOL_RIGHT, LV_SYMBOL_BACKSPACE, LV_SYMBOL_OK}) emojiMap[n++] = k;
  emojiMap[n] = "";
  layout(keys, emojiMap);
}

static void onKey(lv_event_t* e) {
  lv_obj_t* keys = lv_event_get_target_obj(e);
  uint32_t id = lv_buttonmatrix_get_selected_button(keys);
  if (id == LV_BUTTONMATRIX_BUTTON_NONE) return;
  const char* t = lv_buttonmatrix_get_button_text(keys, id);
  if (!t) return;
  fxTap();
  static bool capital = false;
  if (!strcmp(t, LV_SYMBOL_OK)) return typingClose(true);
  if (!strcmp(t, LV_SYMBOL_BACKSPACE)) return lv_textarea_delete_char(typeArea);
  if (!strcmp(t, SHIFT_KEY)) {
    capital = shownKeys == lowerKeys();
    return layout(keys, capital ? upperKeys() : lowerKeys());
  }
  if (!strcmp(t, EMOJI_KEY)) return showEmoji(keys, 0);
  if (shownKeys == emojiMap && !strcmp(t, LV_SYMBOL_LEFT)) return showEmoji(keys, emojiPage - 1);
  if (shownKeys == emojiMap && !strcmp(t, LV_SYMBOL_RIGHT)) return showEmoji(keys, emojiPage + 1);
  if (!strcmp(t, "123")) return layout(keys, DIGITS);
  if (!strcmp(t, "#+=")) return layout(keys, MARKS);
  if (!strcmp(t, "abc")) return layout(keys, lowerKeys());
  bool wasUpper = shownKeys == upperKeys();
  lv_textarea_add_text(typeArea, !strcmp(t, "space") ? " " : t);
  if (wasUpper) layout(keys, lowerKeys());  // one capital, as on a phone
}

static void onTypingClose(lv_event_t*) { typingClose(false); }

void typeText(const char* title, const String& initial, int limit, void (*done)(const String&), bool code) {
  if (typeLayer) return;
  typeDone = done;
  typingCode = code;
  typeLayer = box(lv_layer_top(), 0, 0, 320, 240, pal->bg, 0);
  lv_obj_set_clickable(typeLayer, true);
  typeArea = lv_textarea_create(typeLayer);
  lv_textarea_set_one_line(typeArea, true);
  lv_obj_set_pos(typeArea, 38, 3);
  lv_obj_set_size(typeArea, 278, 40);
  lv_obj_set_style_text_font(typeArea, withEmoji(&owlyFont16), 0);
  lv_textarea_set_max_length(typeArea, limit);
  lv_textarea_set_placeholder_text(typeArea, title);
  lv_textarea_set_text(typeArea, initial.c_str());
  lv_obj_add_state(typeArea, LV_STATE_FOCUSED);  // shows the cursor
  backBar(typeLayer, "", onTypingClose, 9);  // the arrow every screen has, to leave without saving

  lv_obj_t* keys = lv_buttonmatrix_create(typeLayer);
  lv_obj_remove_style_all(keys);
  lv_obj_set_pos(keys, 0, 46);
  lv_obj_set_size(keys, 320, 194);
  lv_obj_set_style_pad_all(keys, 2, 0);
  lv_obj_set_style_pad_gap(keys, 3, 0);
  lv_obj_set_style_text_font(keys, withEmoji(&owlyFont20), LV_PART_ITEMS);
  lv_obj_set_style_text_color(keys, hex(pal->text), LV_PART_ITEMS);
  lv_obj_set_style_bg_opa(keys, LV_OPA_COVER, LV_PART_ITEMS);
  lv_obj_set_style_bg_color(keys, hex(pal->raised), LV_PART_ITEMS);
  lv_obj_set_style_bg_color(keys, hex(pal->card), LV_PART_ITEMS | LV_STATE_CHECKED);
  lv_obj_set_style_bg_color(keys, hex(SIGNAL), LV_PART_ITEMS | LV_STATE_PRESSED);
  lv_obj_set_style_text_color(keys, hex(PAPER), LV_PART_ITEMS | LV_STATE_PRESSED);
  lv_obj_set_style_radius(keys, 8, LV_PART_ITEMS);
  layout(keys, lowerKeys());
  lv_obj_add_event_cb(keys, onKey, LV_EVENT_VALUE_CHANGED, nullptr);
}

bool typingOpen() { return typeLayer; }

void typingKeys() {
  if (input::clicked(input::LEFT)) lv_textarea_cursor_left(typeArea);
  if (input::clicked(input::RIGHT)) lv_textarea_cursor_right(typeArea);
  if (input::clicked(input::MIDDLE)) typingClose(true);
}
