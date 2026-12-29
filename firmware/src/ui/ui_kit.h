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

lv_color_t hex(uint32_t c);
bool darkTheme();
void applyTheme();
bool themeStale();  // evening has come, or another theme was chosen, since the colours were last set

// ---- time of day, as chosen in Settings ----
String timeOfDay(int hour, int minute);   // "9:41 PM" or "21:41"
String timeDigits(int hour, int minute);  // "9:41" or "21:41"
const char* amPm(int hour);               // "AM", "PM", or "" on the 24-hour clock

// ---- the e-paper theme ----
// Everything drawn is mapped to sixteen shades between ink and paper just before it reaches
// the panel, so pictures, icons and card apps follow without knowing about it.
bool paperTheme();
bool themeIsPaper(int i);
bool themeFixed();  // always dark or always light, whatever Appearance says
// Pixels in the display's byte order; (x, y, width) place them on screen for the paper's grain.
// `negative` is for things drawn light on black, which become ink on paper.
void paperPixels(uint16_t* pixels, int x, int y, int w, int h, bool negative = false);
uint32_t paperColour(uint32_t rgb, bool negative = false);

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

// ---- lists and rows ----
lv_obj_t* makeList(lv_obj_t* screen, int top = 30, int height = 210);
lv_obj_t* card(lv_obj_t* list, int height);
void section(lv_obj_t* list, const char* title);
void toggleRow(lv_obj_t* list, const char* title, bool* value, void (*changed)());
void sliderRow(lv_obj_t* list, const char* title, uint8_t* value, int max, void (*changed)(bool done));
void segmentRow(lv_obj_t* list, const char* title, uint8_t* value, const char* const* map, void (*changed)());
void infoRow(lv_obj_t* list, const char* key, const String& value);

// ---- dot-matrix type, for the things you read from across a desk ----
void dotText(lv_layer_t* layer, const String& text, float x, float y, float pitch, uint32_t colour,
             bool solid = false);
float dotWidth(const String& text, float pitch);
uint8_t dotColumn(char c, int column);  // of the 5 x 7 glyph, bit 0 at the top
lv_obj_t* dotLabel(lv_obj_t* parent, const String& text, int x, int y, float pitch, uint32_t colour);
void dotSet(lv_obj_t* dotLabel, const String& text);  // same length or shorter

// ---- drawing ----
void shape(lv_layer_t* layer, float x, float y, float w, float h, uint32_t colour,
           int radius = LV_RADIUS_CIRCLE);  // centred on (x, y)
void stroke(lv_layer_t* layer, float x1, float y1, float x2, float y2, int width, uint32_t colour);
void triangle(lv_layer_t* layer, float x1, float y1, float x2, float y2, float x3, float y3, uint32_t colour);
void drawBattery(lv_layer_t* layer, float x, float y, float w, float h, int level, bool plugged,
                 uint32_t behind);

enum class Icon : uint8_t {
  Inbox, Agents, Remote, Mic, Folder, Play, Owl, Settings, Apps, Sun, Speaker, Bell, Battery, Card, Info,
  Bluetooth, Text, Wave, Calc, Timer, Code, Wifi, Torch, Moon,
  Dice, Ball, Pencil, Heart, Star, Clock, Check, Wallet, Camera,
  Cloud, Partly, Fog, Rain, Snow, Storm,  // the weather, from the sky of core/weather.h
  Globe, Chat, Qr, Palette,
  // The owl on a postage stamp, with something of its own on its chest: nothing, a bow tie, a globe, a letter, a
  // note, a coin, a song. The stamps stand for the kinds of card.
  StampTie, StampGlobe, StampMail, StampNote, StampCoin, StampMusic
};
// The icon a card app asks for by name ("dice", "ball", "game"...). False, and no change, if unknown.
bool iconByName(const char* name, Icon& icon);
void drawIcon(lv_layer_t* layer, Icon icon, float cx, float cy, float k, uint32_t ink, uint32_t cut);
// A round icon: monochrome by default, red only where it matters.
lv_obj_t* iconTile(lv_obj_t* parent, int x, int y, int size, uint32_t colour, Icon icon);
// An icon on its own, in this ink, on a card.
lv_obj_t* glyph(lv_obj_t* parent, int x, int y, int size, uint32_t ink, Icon icon);
// The same in a colour of the app's own choosing: white or black ink, whichever reads.
lv_obj_t* colourTile(lv_obj_t* parent, int x, int y, int size, uint32_t colour, Icon icon);
// Who a message is from, as a round badge: a drawing for Owly's own, else the app's initial.
// One colour with the theme; the accent only when it is calling for you.
lv_obj_t* appBadge(lv_obj_t* parent, int x, int y, int size, const String& app, bool urgent);
lv_obj_t* navRow(lv_obj_t* list, Icon icon, uint32_t colour, const String& title, const String& value,
                 lv_event_cb_t clicked, intptr_t data = 0);

// ---- the mascot ----
// The screen's grid, on a 320x240 panel. Everything keeps clear of the edges by the same amounts.
const int MARGIN = 8;              // between the edge of the screen and anything you can press
const int BOTTOM = 240 - MARGIN;   // no key reaches below this
const int KEY_H = 44;              // a screen's main button, a comfortable target

struct OwlPose {
  float lookX = 0, lookY = 0;  // -1..1
  float open = 1;              // eyelids
  float bob = 0, flap = 0;     // pixels at k = 1
  float lean = 0;              // sideways, pixels at k = 1
  bool happy = false;          // eyes curve into a smile
  bool dizzy = false;
  bool alert = false;          // red badge
  int brow = 0;                // 1 cross, -1 sad
  int wink = 0;                // -1 the left eye, 1 the right
  bool love = false, sweat = false;
  int orbit = 0;               // 0 = none; otherwise a clock for the working dots
  int32_t carve = -1;          // the colour behind: given it, the right half breaks into pixels
  uint8_t wear = 0;            // what it has on; idlePose() gives your own owl's
};
void drawOwl(lv_layer_t* layer, float cx, float cy, float k, const OwlPose& pose);
// Four bars for a Bluetooth signal in dBm: 17 x 11.
void signalBars(lv_obj_t* parent, int x, int y, int rssi);
OwlPose idlePose();  // gentle breathing, blinking and looking around
