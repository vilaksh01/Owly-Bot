// SPDX-License-Identifier: Apache-2.0
// Settings, grouped the way phones do it: a short list of topics, each with its own page.
#include <M5Unified.h>
#include <SD.h>
#include <esp_mac.h>
#include <nvs_flash.h>
#include <lvgl.h>

#include "apps/apps.h"
#include "script/library.h"
#include "script/script.h"
#include "apps/welcome.h"
#include "apps/settings_time.h"
#include "net/ble.h"
#include "hal/board.h"
#include "net/net.h"
#include "hal/fx.h"
#include "core/settings.h"
#include "core/state.h"
#include "core/store.h"
#include "ui/ui_kit.h"
#include "core/version.h"
#include "hal/ota.h"
#include "ui/fonts.h"
#include "ui/saver.h"
#include "ui/ui.h"
#include "ui/wallpaper.h"

enum Section {
  ROOT, HOMESCREEN, DISPLAY_, SOUND, NOTIFY, BATTERY, STORAGE, ABOUT, WALLPAPER, SCREENSAVER, DATETIME, SETCLOCK, APPLIST, FACTORY
};
static const char* const HEADINGS[] = {"", "Home screen", "Display", "Sound and haptics", "Notifications",
                                       "Battery", "Storage", "About", "Wallpaper", "Screensaver",
                                       "Date and time", "Set date and time", "Apps",
                                       "Factory reset"};
static Section section_ = ROOT;
static bool eraseFiles = false;  // the card is left alone unless asked

static void onOpen(lv_event_t* e) {
  eraseFiles = false;
  section_ = (Section)(intptr_t)lv_event_get_user_data(e);
  rebuildPage();
}
static void onDevices(lv_event_t*) { showDevices(); }
static void onCardUpdate(lv_event_t*) { updateFromCard(); }

// ---------------------------------------------------------------- changes
static void save() { settingsSave(); }
static void themeChanged() {
  settingsSave();
  rebuildPage();
}
static void saverChanged() {
  settingsSave();
  M5.Display.setBrightness(screenBrightness());
  rebuildPage();
}
static void feedbackChanged() {  // play it, so you hear and see the choice
  settingsSave();
  alert(Alert::Soft);
}
static void brightnessSlid(bool done) {
  M5.Display.setBrightness(screenBrightness());
  if (done) settingsSave();
}
static void volumeSlid(bool done) {
  if (done) feedbackChanged();
}

static void saveWords(const String& s) {
  storeSetImportantWords(s);
  toast("Saved", "Important words", SIGNAL);
}
static void onEditWords(lv_event_t*) {
  typeText("Important words, separated by commas", storeImportantWords(), 120, saveWords);
}

static void onSpot(lv_event_t* e) {  // each tap moves a Home spot to the next app
  int spot = (int)(intptr_t)lv_event_get_user_data(e);
  cfg.dock[spot] = (cfg.dock[spot] + 1) % launcherCount();
  settingsSave();
  rebuildPage();
}

static void onUnpair(lv_event_t*) {
  bleForgetAll();
  toast("Devices forgotten", "Pair them again", SIGNAL);
  alert(Alert::Normal);
}

// ---- factory reset ----
// False as soon as something will not go, so that it cannot go round for ever.
static bool removeTree(const String& folder, int depth = 0) {
  for (;;) {
    File dir = SD.open(folder);
    File entry = dir ? dir.openNextFile() : File();
    if (!entry) break;
    String child = entry.path();
    bool isFolder = entry.isDirectory();
    entry.close();
    dir.close();
    if (!(isFolder && depth < 8 ? removeTree(child, depth + 1) : SD.remove(child))) return false;
  }
  return SD.rmdir(folder);
}

static void factoryReset() {
  scriptStop();
  netOff();
  if (storeReady()) {
    // What Owly noted down about its owner goes either way; what you made goes only if asked.
    for (const char* name : {"config.json", "names.json", "usage.json", "messages.csv", "approvals.csv"}) {
      SD.remove(String("/owly/") + name);
      SD.remove(String("/owly/") + name + ".old");
    }
    if (eraseFiles) removeTree("/owly");
  }
  nvs_flash_erase();  // settings, pairings, networks, lists and the owl, all at once
  esp_restart();      // and Owly starts as it did out of the box
}

static void onFactoryReset(lv_event_t*) {
  lv_obj_t* over = box(lv_layer_top(), 0, 0, 320, 240, 0x000000, 0);
  lv_obj_center(label(over, "Erasing...", &owlyFont20, 0xFFFFFF, 0, 0));
  lv_refr_now(nullptr);
  factoryReset();
}

static void note(lv_obj_t* list, const char* first, const char* second) {
  lv_obj_t* c = card(list, 58);
  label(c, first, &owlyFont14, pal->text, 14, 10, 280);
  label(c, second, &owlyFont14, pal->text, 14, 31, 280);
}

static void factoryPage(lv_obj_t* list) {
  note(list, "Erases settings, pairings,", "Wi-Fi, lists and your owl.");
  if (storeReady()) toggleRow(list, "Also erase my files", &eraseFiles, nullptr);
  note(list, "Then remove Owly from your", "phone's Bluetooth list.");
  confirmButton(list, "Erase and restart", "Tap again to erase", 0, 0, 304, 46, onFactoryReset);
}

// ---------------------------------------------------------------- pages
static String gigabytes(uint64_t bytes) {
  return bytes >= 1000000000ULL ? String(bytes / 1e9, 1) + " GB" : String((uint32_t)(bytes / 1000000)) + " MB";
}

// ---- what is running, and what is installed ----
static const int MOST = 40;
static String programs[MOST];  // the rows on screen: apps first, then scripts
static int appRows = 0, programRows = 0;

static void onRemove(lv_event_t* e) {
  int i = (int)(intptr_t)lv_event_get_user_data(e);
  if (i < 0 || i >= programRows) return;
  String name = programs[i];
  bool app = i < appRows, gone;
  if (scriptRunning() && scriptName() == name && scriptIsApp() == app) scriptStop();
  if (app) {
    gone = SD.remove("/owly/apps/" + name);
    SD.remove("/owly/apps/" + name.substring(0, name.length() - 4) + ".png");  // its icon, if it has one
  } else {
    if (scriptIsStartup(name)) scriptSetStartup("");
    gone = libraryRemove(name);
  }
  if (!gone) toast("Not removed", "Check the card", SIGNAL);
  rebuildPage();
}

static void programRow(lv_obj_t* list, int i) {
  lv_obj_t* c = card(list, 52);
  String name = appTitle(programs[i]);
  if (i >= appRows && scriptIsStartup(programs[i])) name += " (at start)";
  label(c, name, &owlyFont16, pal->text, 14, 16, 160);
  confirmButton(c, "Remove", "Tap again", 188, 4, 108, 44, onRemove, i);
}

static void programsPage(lv_obj_t* list) {
  if (scriptRunning() || cfg.startup[0]) section(list, "NOW");
  if (scriptRunning()) {
    lv_obj_t* c = card(list, 52);
    label(c, appTitle(scriptName()), &owlyFont16, pal->text, 14, 16, 160);
    pressable(button(c, "Stop", 188, 4, 108, 44, SIGNAL, PAPER), [](lv_event_t*) {
      scriptStop();
      rebuildPage();
    });
  }
  if (cfg.startup[0])
    navRow(list, Icon::Clock, pal->raised, "Runs at start", appTitle(cfg.startup) + " - tap to turn off",
           [](lv_event_t*) {
             scriptSetStartup("");
             rebuildPage();
           });
  appRows = scriptApps(programs, MOST);
  programRows = appRows + scriptList(programs + appRows, MOST - appRows);
  if (!programRows) return (void)infoRow(list, "Nothing installed", "");
  if (appRows) section(list, "APPS");
  for (int i = 0; i < appRows; i++) programRow(list, i);
  if (programRows > appRows) section(list, "SCRIPTS");
  for (int i = appRows; i < programRows; i++) programRow(list, i);
}

static void root(lv_obj_t* list) {
  int linked = 0;
  for (auto& d : st.devices) linked += d.used;
  if (updateOnCard())
    navRow(list, Icon::Card, SIGNAL, "Update on the card", "Tap to review", onCardUpdate);
  navRow(list, Icon::Bluetooth, pal->raised, "Devices", linked ? String(linked) + " connected" : "Nothing connected",
         onDevices);
  static const char* const looks[] = {"Auto", "Dark", "Light"};
  static const char* const naps[] = {"10 s", "20 s", "1 min", "5 min"};
  static const char* const volumes[] = {"off", "low", "medium", "high"};
  static const char* const strengths[] = {"off", "low", "high"};
  navRow(list, Icon::Apps, pal->raised, "Home screen",
         String(launcherName(cfg.dock[0])) + ", " + launcherName(cfg.dock[1]) + ", " + launcherName(cfg.dock[2]),
         onOpen, HOMESCREEN);
  navRow(list, Icon::Sun, pal->raised, "Display",
         String(themeFixed() ? themeName(cfg.skin) : looks[cfg.theme % 3]) + ", off after " + naps[cfg.sleep % 4], onOpen, DISPLAY_);
  navRow(list, Icon::Clock, pal->raised, "Date and time", timeSettingsSummary(), onOpen, DATETIME);
  navRow(list, Icon::Speaker, pal->raised, "Sound and haptics",
         String("Volume ") + volumes[cfg.sound % 4] + ", vibration " + strengths[cfg.buzz % 3], onOpen, SOUND);
  navRow(list, Icon::Bell, pal->raised, "Notifications", cfg.quiet ? "Do Not Disturb is on" : "Do Not Disturb, privacy",
         onOpen, NOTIFY);
  navRow(list, Icon::Battery, pal->raised, "Battery",
         String(batteryPercent()) + "%" + (cableIn() ? ", charging" : ""), onOpen, BATTERY);
  navRow(list, Icon::Card, pal->raised, "Storage", storeSummary(), onOpen, STORAGE);
  navRow(list, Icon::Apps, pal->raised, "Apps", scriptRunning() ? appTitle(scriptName()) + " is running" : String("Stop or remove"),
         onOpen, APPLIST);
  toggleRow(list, "Meet Owlys nearby", &cfg.meet, save);
  navRow(list, Icon::Owl, pal->raised, "Set up again", "Names, look, pairing, Wi-Fi",
         [](lv_event_t*) { welcomeShow(); });
  navRow(list, Icon::Owl, SIGNAL, "About Owly", "Version " OWLY_VERSION, onOpen, ABOUT);
}

static void homeScreen(lv_obj_t* list) {
  static const char* const spots[] = {"Left", "Middle", "Right"};
  for (int i = 0; i < 3; i++) {
    lv_obj_t* c = card(list, 50);
    label(c, spots[i], &owlyFont16, pal->text, 14, 16);
    lv_obj_t* v = label(c, String(launcherName(cfg.dock[i])) + "  " LV_SYMBOL_REFRESH, &owlyFont14,
                        pal->accent, 0, 0);
    lv_obj_align(v, LV_ALIGN_RIGHT_MID, -14, 0);
    pressable(c, onSpot, i);
  }
  toggleRow(list, "Clock instead of owl", &cfg.homeClock, save);
}

static void onSwatch(lv_event_t* e) {
  cfg.skin = (uint8_t)(intptr_t)lv_event_get_user_data(e);
  settingsSave();
  rebuildPage();
}

// Four to a row: every theme on screen, and easy to hit. Each is named, because on e-paper
// all the colours are the same grey; the chosen one is filled in.
static void swatches(lv_obj_t* list) {
  lv_obj_t* c = card(list, 30 + (themeCount() + 3) / 4 * 58);
  label(c, "Theme", &owlyFont14, pal->text, 12, 8);
  for (int i = 0; i < themeCount(); i++) {
    bool on = i == cfg.skin % themeCount(), paper = themeIsPaper(i);
    lv_obj_t* key = box(c, 9 + i % 4 * 73, 30 + i / 4 * 58, 67, 52, on ? pal->text : pal->raised, 12);
    // E-paper is shown as the paper it is: its ink would vanish on a dark card.
    lv_obj_t* dot = box(key, 24, 7, 18, 18, paper ? 0xECEAE2 : themeAccent(i), LV_RADIUS_CIRCLE);
    if (paper) {
      lv_obj_set_style_border_width(dot, 2, 0);
      lv_obj_set_style_border_color(dot, hex(pal->dim), 0);
    }
    lv_obj_align(label(key, themeName(i), &owlyFont12, on ? pal->bg : pal->text, 0, 0), LV_ALIGN_BOTTOM_MID, 0, -6);
    pressable(key, onSwatch, i);
  }
}

// ---------------------------------------------------------------- wallpaper and screensaver
static void onWall(lv_event_t* e) {
  cfg.wall = (uint8_t)(intptr_t)lv_event_get_user_data(e);
  settingsSave();
  rebuildPage();
}

static void wallpapers(lv_obj_t* list) {  // three to a row, the chosen one rimmed
  lv_obj_set_flex_flow(list, LV_FLEX_FLOW_ROW_WRAP);
  lv_obj_set_style_pad_column(list, 8, 0);
  lv_obj_set_style_pad_row(list, 8, 0);
  int count = wallCount();
  for (int i = 0; i < count; i++) {
    lv_obj_t* cell = box(list, 0, 0, 96, THUMB_HEIGHT, pal->card, 10);
    lv_obj_set_style_clip_corner(cell, true, 0);
    if (const lv_image_dsc_t* small = wallThumb(i)) lv_image_set_src(lv_image_create(cell), small);
    else lv_obj_center(label(cell, i ? "Unreadable" : "Plain", &owlyFont12, pal->dim, 0, 0));
    if (i == cfg.wall || (i == 0 && cfg.wall >= count)) {
      lv_obj_t* rim = box(cell, 0, 0, 96, THUMB_HEIGHT, pal->bg, 10);
      lv_obj_set_style_bg_opa(rim, LV_OPA_TRANSP, 0);
      lv_obj_set_style_border_width(rim, 3, 0);
      lv_obj_set_style_border_color(rim, hex(SIGNAL), 0);
    }
    pressable(cell, onWall, i);
  }
  label(list, "Add pictures on the web page", &owlyFont12, pal->dim, 0, 0, 0);
}

static void onSaver(lv_event_t* e) {
  cfg.saver = (uint8_t)(intptr_t)lv_event_get_user_data(e);
  settingsSave();
  rebuildPage();
}
static void onTrySaver(lv_event_t*) { uiShowSaver(cfg.saver); }

static void screensavers(lv_obj_t* list) {
  static uint8_t when;
  static const char* const whens[] = {"Screen off", "Screensaver", ""};
  if (cfg.saver)
    pressable(button(list, "Preview", 0, 0, 304, 46, pal->text, pal->bg), onTrySaver);
  for (int i = 0; i < saverCount(); i++) {
    bool on = cfg.saver == i;
    lv_obj_t* c = card(list, 48);
    lv_obj_set_style_bg_color(c, hex(pal->raised), LV_STATE_PRESSED);
    label(c, saverName(i), &owlyFont16, pal->text, 14, 15);
    if (on) lv_obj_align(label(c, LV_SYMBOL_OK, &owlyFont16, SIGNAL, 0, 0), LV_ALIGN_RIGHT_MID, -16, 0);
    pressable(c, onSaver, i);
  }
  when = cfg.saverAlways;
  segmentRow(list, "On battery", &when, whens, [] {
    cfg.saverAlways = when == 1;
    settingsSave();
  });
}

static void display(lv_obj_t* list) {
  static const char* const themes[] = {"Auto", "Dark", "Light", ""};
  static const char* const sleeps[] = {"10 s", "20 s", "1 m", "5 m", ""};
  swatches(list);
  navRow(list, Icon::Apps, pal->raised, "Wallpaper", wallName(cfg.wall), onOpen, WALLPAPER);
  navRow(list, Icon::Moon, pal->raised, "Screensaver", saverName(cfg.saver), onOpen, SCREENSAVER);
  if (!themeFixed()) segmentRow(list, "Appearance", &cfg.theme, themes, themeChanged);
  sliderRow(list, "Brightness", &cfg.bright, 3, brightnessSlid);
  segmentRow(list, "Screen timeout", &cfg.sleep, sleeps, save);
}

static void onRingtone(lv_event_t* e) {
  cfg.ringtone = (uint8_t)(intptr_t)lv_event_get_user_data(e);
  settingsSave();
  fxRingtonePreview();
  rebuildPage();
}

static void sound(lv_obj_t* list) {
  static const char* const levels[] = {"Off", "Low", "High", ""};
  sliderRow(list, "Volume", &cfg.sound, 3, volumeSlid);
  segmentRow(list, "Vibration", &cfg.buzz, levels, feedbackChanged);
  segmentRow(list, "Side lights", &cfg.lights, levels, feedbackChanged);
  static const char* const glows[] = {"Auto", "On", "Off", ""};
  segmentRow(list, "Lights with screen on", &cfg.glow, glows, save);
  toggleRow(list, "Owl sounds", &cfg.owlSounds, save);
  section(list, "ALARM");
  static const char* const loud[] = {"Low", "Mid", "High", ""};
  segmentRow(list, "Alarm volume", &cfg.alarmVolume, loud, [] {
    settingsSave();
    fxRingtonePreview();
  });
  toggleRow(list, "Gradual volume", &cfg.gentle, save);
  for (int i = 0; i < fxRingtoneCount(); i++) {
    lv_obj_t* c = card(list, 46);
    lv_obj_set_style_bg_color(c, hex(pal->raised), LV_STATE_PRESSED);
    label(c, fxRingtoneName(i), &owlyFont16, pal->text, 14, 14);
    if (i == cfg.ringtone) lv_obj_align(label(c, LV_SYMBOL_OK, &owlyFont16, SIGNAL, 0, 0), LV_ALIGN_RIGHT_MID, -16, 0);
    pressable(c, onRingtone, i);
  }
  infoRow(list, "Custom sound", "/owly/sounds/alarm.wav");
}

static void notifications(lv_obj_t* list) {
  toggleRow(list, "Do Not Disturb", &cfg.quiet, save);
  toggleRow(list, "Hide previews", &cfg.hide, save);
  lv_obj_t* words = card(list, 52);
  label(words, "Important words  " LV_SYMBOL_EDIT, &owlyFont14, pal->text, 12, 8);
  label(words, storeImportantWords(), &owlyFont12, pal->dim, 12, 29, 280);
  pressable(words, onEditWords);
}

static void battery(lv_obj_t* list) {
  static const char* const savers[] = {"Off", "Auto", "On", "Max", ""};
  segmentRow(list, "Battery saver", &cfg.power, savers, saverChanged);
  infoRow(list, "Battery level", String(batteryPercent()) + "%");
  infoRow(list, "Voltage", String(M5.Power.getBatteryVoltage() / 1000.0f, 2) + " V");
  infoRow(list, "Status", cableIn() ? (batteryPercent() >= 100 ? "Charged" : "Charging") : "On battery");
  if (cableIn()) return;
  // What it is drawing this moment, and roughly how long that would last.
  int draw = -M5.Power.getBatteryCurrent();
  if (draw < 20) return;
  int minutes = batteryPercent() * board::BATTERY_MAH * 60 / 100 / draw;
  infoRow(list, "Current draw", String(draw) + " mA");
  infoRow(list, "Time remaining", String(minutes / 60) + " h " + String(minutes % 60) + " min");
}

static void storage(lv_obj_t* list) {
  if (!storeReady()) {
    infoRow(list, "SD card", "Not found");
    return;
  }
  uint64_t total = SD.totalBytes(), used = SD.usedBytes();
  lv_obj_t* c = card(list, 62);
  label(c, gigabytes(used) + " used", &owlyFont16, pal->text, 12, 8);
  lv_obj_align(label(c, gigabytes(total), &owlyFont12, pal->dim, 0, 0), LV_ALIGN_TOP_RIGHT, -12, 11);
  box(c, 12, 40, 280, 10, pal->raised, 5);
  int w = total ? max<int>(10, 280.0f * used / total) : 10;
  box(c, 12, 40, w, 10, SIGNAL, 5);
  navRow(list, Icon::Folder, pal->raised, "Files", "Browse files", [](lv_event_t*) { openPage(FILES); });
  infoRow(list, "Voice notes", "/owly/notes");
  infoRow(list, "Settings file", "/owly/config.json");
}

static void about(lv_obj_t* list) {
  lv_obj_t* hero = card(list, 96);
  iconTile(hero, 16, 16, 64, SIGNAL, Icon::Owl);
  dotLabel(hero, "OWLY", 100, 24, 5, pal->text);
  label(hero, "Version " OWLY_VERSION, &owlyFont14, pal->dim, 100, 66);

  uint8_t mac[6] = {};
  esp_read_mac(mac, ESP_MAC_BT);
  char address[18];
  snprintf(address, sizeof(address), "%02X:%02X:%02X:%02X:%02X:%02X", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  uint32_t up = millis() / 60000;

  section(list, "DEVICE");
  infoRow(list, "Owl's name", petName());
  infoRow(list, "Bluetooth name", bleName());
  infoRow(list, "Web address", netWebName());
  infoRow(list, "Bluetooth address", address);
  infoRow(list, "Model", "M5Stack Core2");
  infoRow(list, "Processor", String(ESP.getChipModel()) + ", " + ESP.getChipCores() + " cores");
  infoRow(list, "Clock speed", String(getCpuFrequencyMhz()) + " MHz");
  infoRow(list, "Flash", String(ESP.getFlashChipSize() / 1048576) + " MB");
  infoRow(list, "External RAM", String((ESP.getPsramSize() + 524288) / 1048576) + " MB");
  infoRow(list, "Free RAM", String(ESP.getFreeHeap() / 1024) + " KB");
  infoRow(list, "Uptime", up >= 60 ? String(up / 60) + " h " + String(up % 60) + " min" : String(up) + " min");
  section(list, "SOFTWARE");
  infoRow(list, "License", "Apache-2.0");
  infoRow(list, "Build date", __DATE__);
  infoRow(list, "Operating system", String("FreeRTOS ") + tskKERNEL_VERSION_NUMBER);
  infoRow(list, "Graphics", String("LVGL ") + lv_version_major() + "." + lv_version_minor() + "." + lv_version_patch());
  section(list, "RESET");
  confirmButton(list, "Forget all devices", "Tap again to forget", 0, 0, 304, 46, onUnpair);
  navRow(list, Icon::Owl, pal->raised, "Factory reset", "Start again as new", onOpen, FACTORY);
}

static void build(lv_obj_t* scr) {
  int top = 30;
  if (section_ != ROOT) {
    label(scr, HEADINGS[section_], &owlyFont20, pal->text, 14, 32);
    top = 60;
  }
  lv_obj_t* list = makeList(scr, top, 240 - top);
  switch (section_) {
    case HOMESCREEN: homeScreen(list); break;
    case DISPLAY_: display(list); break;
    case SOUND: sound(list); break;
    case NOTIFY: notifications(list); break;
    case BATTERY: battery(list); break;
    case STORAGE: storage(list); break;
    case ABOUT: about(list); break;
    case WALLPAPER: wallpapers(list); break;
    case SCREENSAVER: screensavers(list); break;
    case DATETIME: timeSettings(list); break;
    case SETCLOCK: timeByHand(list, [] { section_ = DATETIME; }); break;
    case APPLIST: programsPage(list); break;
    case FACTORY: factoryPage(list); break;
    default: root(list); break;
  }
}

static void action() {  // page down, wrapping to the top
  lv_obj_t* scr = lv_screen_active();
  for (uint32_t i = 0; i < lv_obj_get_child_count(scr); i++) {
    lv_obj_t* list = lv_obj_get_child(scr, i);
    if (!lv_obj_is_scrollable(list)) continue;
    lv_obj_update_layout(list);
    if (lv_obj_get_scroll_bottom(list) <= 4) lv_obj_scroll_to_y(list, 0, LV_ANIM_ON);
    else lv_obj_scroll_by_bounded(list, 0, -130, LV_ANIM_ON);
  }
}

static bool back() {
  if (section_ == ROOT) return false;
  section_ = section_ == WALLPAPER || section_ == SCREENSAVER ? DISPLAY_
             : section_ == SETCLOCK                           ? DATETIME
             : section_ == FACTORY                            ? ABOUT
                                                              : ROOT;
  return true;
}
static void enter() {
  section_ = ROOT;
  wallRescan();  // pictures may have been added since
}

void settingsOpenClock() {
  section_ = SETCLOCK;
  rebuildPage();
}

const App settingsApp = {"Settings", build, nullptr, action, back, enter, false};
