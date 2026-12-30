// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The weather where you are, and a map to scan with your phone. The place and the readings come from
// the web page or the computer's bridge (see core/data/place.h); tap the temperature for °C or °F.
#include <ArduinoJson.h>
#include <math.h>

#include "apps/apps.h"
#include "core/text/plain_text.h"
#include "core/built_from.h"
#include "core/settings.h"
#include "net/ble.h"
#include "core/state.h"
#include "core/data/place.h"
#include "ui/fonts.h"
#include "ui/ui_kit.h"

LV_FONT_DECLARE(owly_digits_40)

namespace {

bool mapShown = false;
uint32_t askedAt = 0;  // when a town was sent to the computer to look up

Icon iconFor(Sky sky, bool day) {
  switch (sky) {
    case Sky::Clear: return day ? Icon::Sun : Icon::Moon;
    case Sky::Partly: return Icon::Partly;
    case Sky::Cloudy: return Icon::Cloud;
    case Sky::Fog: return Icon::Fog;
    case Sky::Drizzle:
    case Sky::Rain: return Icon::Rain;
    case Sky::Snow: return Icon::Snow;
    case Sky::Storm: return Icon::Storm;
  }
  return Icon::Cloud;
}

void onUnit(lv_event_t*) {
  cfg.fahrenheit = !cfg.fahrenheit;
  settingsSave();
  rebuildPage();
}
void onMap(lv_event_t*) {
  mapShown = true;
  rebuildPage();
}

const Device* computer() {  // one with the bridge: it can look a town up
  for (const Device& d : st.devices)
    if (d.used && d.bridge && !d.phone) return &d;
  return nullptr;
}

void onCity(const String& text) {
  String name = plain(text, 23);
  if (!name.length()) return;
  const Device* far = computer();
  if (!far) return (void)toast("Weather", "No computer to ask", SIGNAL);
  JsonDocument d;
  d["cmd"] = "find", d["name"] = name;
  String line;
  serializeJson(d, line);
  bleSend(far->conn, line);
  askedAt = millis() | 1;
  rebuildPage();
}
void onSetPlace(lv_event_t*) { typeText("Town or city", "", 23, onCity); }

void empty(lv_obj_t* scr, Icon icon, const String& title, const String& detail = "", bool ask = false) {
  iconTile(scr, 128, 52, 64, pal->raised, icon);
  lv_obj_align(label(scr, title, &owlyFont20, pal->text, 0, 0, 280), LV_ALIGN_TOP_MID, 0, 128);
  if (detail.length()) lv_obj_align(label(scr, detail, &owlyFont12, pal->dim, 0, 0, 280), LV_ALIGN_TOP_MID, 0, 158);
  if (ask) pressable(button(scr, "Set place", 60, BOTTOM - KEY_H, 200, KEY_H, pal->accent, PAPER), onSetPlace);
}

void stat(lv_obj_t* scr, int x, const char* key, const String& value) {
  lv_obj_t* c = box(scr, x, 136, 146, 44, pal->card, 14);
  label(c, key, &owlyFont12, pal->dim, 14, 6);
  label(c, value, &owlyFont16, pal->text, 14, 21, 120);
}

void buildMap(lv_obj_t* scr, const Place& place) {
  lv_obj_align(label(scr, place.name[0] ? place.name : "Map", &owlyFont16, pal->text, 0, 0, 280), LV_ALIGN_TOP_MID, 0, 34);
  lv_obj_t* plate = box(scr, 90, 62, 140, 140, 0xFFFFFF, 16);
  lv_obj_t* code = lv_qrcode_create(plate);
  lv_qrcode_set_size(code, 124);
  lv_qrcode_set_dark_color(code, hex(0x000000));
  lv_qrcode_set_light_color(code, hex(0xFFFFFF));
  std::string link = mapLink(place.lat, place.lon);
  lv_qrcode_update(code, link.c_str(), link.length());
  lv_obj_center(code);
  char where[40];
  snprintf(where, sizeof(where), "%.3f, %.3f", place.lat, place.lon);
  lv_obj_align(label(scr, where, &owlyFont12, pal->dim, 0, 0), LV_ALIGN_TOP_MID, 0, 208);
}

Words ageWords;
String ageText() { return weatherAge(weatherAgeSeconds()).c_str(); }
bool looking() { return askedAt && millis() - askedAt < 20000; }

// Everything on the page but the age of the reading, which is changed in place.
BuiltFrom made;
BuiltFrom keyOf() {
  const Place& p = weatherPlace();
  const Weather& w = weatherNow();
  BuiltFrom k;
  if (!p.set) return k.number(looking());
  k.text(p.name).bytes(&p.lat, sizeof(p.lat)).bytes(&p.lon, sizeof(p.lon));
  if (!w.valid) return k.number(computer() != nullptr);
  return k.number(w.tenths).number(w.code).number(w.day).number(w.high).number(w.low).number(w.rain).number(w.wind);
}
bool update() {
  if (!(keyOf() == made)) return false;
  ageWords.say(ageText());
  return true;
}

void build(lv_obj_t* scr) {
  made = keyOf();
  ageWords = Words();
  const Place& place = weatherPlace();
  const Weather& w = weatherNow();
  if (!place.set) {
    if (looking()) return empty(scr, Icon::Partly, "Looking up", "");
    return empty(scr, Icon::Partly, "No place yet", "", true);
  }
  askedAt = 0;
  if (mapShown) return buildMap(scr, place);
  if (!w.valid) return empty(scr, Icon::Cloud, place.name, computer() ? "Getting the weather" : "No computer to ask", true);

  bool f = cfg.fahrenheit;
  Sky sky = weatherSky(w.code);
  lv_obj_t* card1 = box(scr, 12, 34, 296, 96, pal->card, 18);
  glyph(card1, 16, 16, 64, pal->text, iconFor(sky, w.day));

  lv_obj_t* row = box(card1, 96, 8, 190, 48, pal->card, 0);  // the number and its unit, side by side
  lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
  lv_obj_set_style_pad_all(row, 0, 0);
  lv_obj_set_style_pad_column(row, 4, 0);
  lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
  std::string now = tempText(w.tenths, f);
  now.resize(now.size() - 2);  // the number; the unit is set apart
  label(row, now.c_str(), &owly_digits_40, pal->text, 0, 0);
  label(row, f ? "\xC2\xB0""F" : "\xC2\xB0""C", &owlyFont20, pal->dim, 0, 0);
  pressable(row, onUnit);

  label(card1, skyWords(sky), &owlyFont16, pal->text, 96, 58, 190);
  String range = String("H ") + tempText(w.high * 10, f).c_str() + "   L " + tempText(w.low * 10, f).c_str();
  label(card1, range, &owlyFont14, pal->dim, 96, 76, 190);

  stat(scr, 12, "Rain", String((int)w.rain) + "%");
  int wind = f ? (int)lroundf(w.wind * 0.621371f) : (int)w.wind;
  stat(scr, 162, "Wind", String(wind) + (f ? " mph" : " km/h"));

  lv_obj_t* where = label(scr, place.name, &owlyFont14, pal->text, 14, 190, 200);
  lv_obj_set_ext_click_area(where, 8);
  pressable(where, onSetPlace);  // tap the place to choose another
  String age = ageText();
  ageWords.on(label(scr, age, &owlyFont12, pal->dim, 14, 208, 200), &owlyFont12, age);
  pressable(button(scr, "Map", 232, 188, 76, 40, pal->raised, pal->text), onMap);
}

bool back() {
  if (!mapShown) return false;
  mapShown = false;
  rebuildPage();
  return true;
}

void enter() { mapShown = false; }

}  // namespace

const App weatherApp = {"Weather", build, nullptr, nullptr, back, enter, true, nullptr, nullptr, 0, 0, update};
