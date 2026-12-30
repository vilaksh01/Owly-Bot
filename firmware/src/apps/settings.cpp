// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Settings, grouped the way phones do it: a short list of topics, each with its own page.
#include <Arduino.h>
#include <esp_mac.h>
#include <nvs_flash.h>
#include <lvgl.h>

#include "apps/apps.h"
#include "hal/panel.h"
#include "script/library.h"
#include "script/script.h"
#include "apps/welcome.h"
#include "apps/settings_time.h"
#include "net/ble.h"
#include "hal/board.h"
#include "net/net.h"
#include "hal/fx.h"
#include "core/lang.h"
#include "core/settings.h"
#include "hal/power.h"
#include "hal/saving.h"
#include "core/state.h"
#include "core/store.h"
#include "ui/ui_kit.h"
#include "core/version.h"
#include "hal/ota.h"
#include "services/backup.h"
#include "hal/volumes.h"
#include "ui/fonts.h"
#include "ui/views/saver.h"
#include "core/music/music_log.h"
#include "ui/app_icons.h"
#include "ui/views/storage_view.h"
#include "ui/ui.h"
#include "ui/wallpaper.h"

enum Section {
  ROOT, HOMESCREEN, DISPLAY_, SOUND, NOTIFY, BATTERY, STORAGE, ABOUT, WALLPAPER, SCREENSAVER, DATETIME, SETCLOCK, APPLIST, FACTORY, KEYBOARD, LANGUAGE, CREDITS
};
static const char* const HEADINGS[] = {"", "Home screen", "Display and lights", "Sound and haptics", "Notifications",
                                       "Battery", "Storage", "About", "Wallpaper", "Screensaver",
                                       "Date and time", "Set date and time", "Apps",
                                       "Factory reset", "Keyboard", "Language", "Credits"};
static Section section_ = ROOT;
static bool eraseFiles = false;  // the card is left alone unless asked
static int scrolledTo[LANGUAGE + 1];  // where each list was left, for coming back to it

static void goTo(Section next) {
  scrolledTo[section_] = pageScroll();
  section_ = next;
  scrolledTo[next] = 0;
  rebuildPage(0);
}

static void onOpen(lv_event_t* e) {
  eraseFiles = false;
  goTo((Section)(intptr_t)lv_event_get_user_data(e));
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
  panel::light(screenBrightness());
  rebuildPage();
}
static void feedbackChanged() {  // play it, so you hear and see the choice
  settingsSave();
  alert(Alert::Soft);
}
static void brightnessSlid(bool done) {
  panel::light(screenBrightness());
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
    File dir = disk().open(folder);
    File entry = dir ? dir.openNextFile() : File();
    if (!entry) break;
    String child = entry.path();
    bool isFolder = entry.isDirectory();
    entry.close();
    dir.close();
    if (!(isFolder && depth < 8 ? removeTree(child, depth + 1) : disk().remove(child))) return false;
  }
  return disk().rmdir(folder);
}

static void factoryReset() {
  scriptStop();
  netOff();
  if (storeReady()) {
    // What Owly noted down about its owner goes either way; what you made goes only if asked.
    for (const char* name : {"config.json", "names.json", "usage.json", "messages.csv", "approvals.csv"}) {
      disk().remove(String("/owly/") + name);
      disk().remove(String("/owly/") + name + ".old");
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
    gone = disk().remove("/owly/apps/" + name);
    disk().remove("/owly/apps/" + name.substring(0, name.length() - 4) + ".png");  // its icon, if it has one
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
  String by = appAuthor(String(i < appRows ? "/owly/apps/" : "/owly/scripts/") + programs[i]);
  label(c, name, &owlyFont16, pal->text, 14, by.length() ? 6 : 16, 160);
  if (by.length()) label(c, T("by") + " " + by, &owlyFont12, pal->dim, 14, 29, 160);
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
  static const char* const looks[] = {"Auto", "Dark", "Light"};
  static const char* const naps[] = {"10 s", "20 s", "1 min", "5 min"};
  static const char* const volumes[] = {"Off", "Low", "Mid", "High"};
  static const char* const strengths[] = {"Off", "Low", "High"};
  if (updateOnCard())
    navRow(list, Icon::Card, SIGNAL, "Update on the card", "Tap to review", onCardUpdate);
  NetMode mode = netMode();
  navRow(list, Icon::Wifi, pal->raised, "Wi-Fi",
         mode == NetMode::Hotspot ? T("Hotspot") + " " + netName() : netOnline() ? netName() : mode == NetMode::Station ? T("Joining...") : T("Off"),
         [](lv_event_t*) { openPage(WIFI); });
  navRow(list, Icon::Bluetooth, pal->raised, "Bluetooth",
         !bleOn() ? T("Off") : linked ? String(linked) + " " + T("connected") : T("On, visible"), onDevices);
  section(list, "ALERTS");
  navRow(list, Icon::Bell, pal->raised, "Notifications", cfg.quiet ? T("Do Not Disturb is on") : T("Do Not Disturb, privacy"),
         onOpen, NOTIFY);
  navRow(list, Icon::Speaker, pal->raised, "Sound and haptics",
         T("Volume") + " " + T(volumes[cfg.sound % 4]) + ", " + T("Vibration") + " " + T(strengths[cfg.buzz % 3]), onOpen, SOUND);
  section(list, "LOOK");
  navRow(list, Icon::Sun, pal->raised, "Display and lights",
         (themeFixed() ? T(themeName(cfg.skin)) : T(looks[cfg.theme % 3])) + ", " + T("Screen off") + " " + naps[cfg.sleep % 4], onOpen, DISPLAY_);
  navRow(list, Icon::Apps, pal->raised, "Home screen",
         T(launcherName(cfg.dock[0])) + ", " + T(launcherName(cfg.dock[1])) + ", " + T(launcherName(cfg.dock[2])),
         onOpen, HOMESCREEN);
  section(list, "SYSTEM");
  navRow(list, Icon::Text, pal->raised, "Language", langName(cfg.lang), onOpen, LANGUAGE);
  navRow(list, Icon::Pencil, pal->raised, "Keyboard", cfg.keypad ? T("Large keys") : T("Standard"), onOpen, KEYBOARD);
  navRow(list, Icon::Clock, pal->raised, "Date and time", timeSettingsSummary(), onOpen, DATETIME);
  navRow(list, Icon::Battery, pal->raised, "Battery",
         String(batteryPercent()) + "%" + (cableIn() ? ", " + T("Charging") : String()), onOpen, BATTERY);
  navRow(list, Icon::Card, pal->raised, "Storage", volumeSummary(), onOpen, STORAGE);
  navRow(list, Icon::Apps, pal->raised, "Apps", scriptRunning() ? appTitle(scriptName()) : T("Stop or remove"),
         onOpen, APPLIST);
  section(list, "OWLY");
  toggleRow(list, "Meet Owlys nearby", &cfg.meet, save);
  navRow(list, Icon::Owl, pal->raised, "Set up again", "Names, look, pairing, Wi-Fi",
         [](lv_event_t*) { welcomeShow(); });
  navRow(list, Icon::Owl, SIGNAL, "About Owly", T("Version") + " " OWLY_VERSION, onOpen, ABOUT);
}

static void homeScreen(lv_obj_t* list) {
  static const char* const spots[] = {"Left", "Middle", "Right"};
  for (int i = 0; i < 3; i++) {
    lv_obj_t* c = card(list, 50);
    label(c, spots[i], &owlyFont16, pal->text, 14, 16);
    lv_obj_t* v = label(c, T(launcherName(cfg.dock[i])) + "  " LV_SYMBOL_REFRESH, &owlyFont14,
                        pal->accent, 0, 0);
    lv_obj_align(v, LV_ALIGN_RIGHT_MID, -14, 0);
    pressable(c, onSpot, i);
  }
  toggleRow(list, "Clock instead of owl", &cfg.homeClock, save);
  static const char* const looks[] = {"Grid", "Bubbles", ""};
  segmentRow(list, "Apps", &cfg.appsLook, looks, save);
  section(list, "OWL");
  static const char* const at12[] = {"9 PM", "10 PM", "11 PM", "12 AM", "1 AM", ""};
  static const char* const at24[] = {"21:00", "22:00", "23:00", "00:00", "01:00", ""};
  static const char* const hours[] = {"5 h", "6 h", "7 h", "8 h", "9 h", "10 h", ""};
  segmentRow(list, "Bedtime", &cfg.bedtime, cfg.hour12 ? at12 : at24, save);
  segmentRow(list, "Sleeps", &cfg.owlSleep, hours, save);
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
  static const char* const levels[] = {"Off", "Low", "High", ""};
  static const char* const glows[] = {"Auto", "On", "Off", ""};
  swatches(list);
  navRow(list, Icon::Apps, pal->raised, "Wallpaper", wallName(cfg.wall), onOpen, WALLPAPER);
  navRow(list, Icon::Moon, pal->raised, "Screensaver", saverName(cfg.saver), onOpen, SCREENSAVER);
  if (!themeFixed()) segmentRow(list, "Appearance", &cfg.theme, themes, themeChanged);
  sliderRow(list, "Brightness", &cfg.bright, 3, brightnessSlid);
  segmentRow(list, "Screen timeout", &cfg.sleep, sleeps, save);
  section(list, "SIDE LIGHTS");
  segmentRow(list, "Alert lights", &cfg.lights, levels, feedbackChanged);
  segmentRow(list, "Lights with screen on", &cfg.glow, glows, save);
  toggleRow(list, "Music lights", &cfg.vibes, save);
  toggleRow(list, "Follow the beat", &cfg.beatMic, save);
}

static void onRingtone(lv_event_t* e) {
  cfg.ringtone = (uint8_t)(intptr_t)lv_event_get_user_data(e);
  settingsSave();
  fxRingtonePreview();
  rebuildPage();
}

static void onClearMusic(lv_event_t*) {
  musicLogForget();
  toast("Music", "History cleared", SIGNAL);
}

static void sound(lv_obj_t* list) {
  static const char* const levels[] = {"Off", "Low", "High", ""};
  sliderRow(list, "Volume", &cfg.sound, 3, volumeSlid);
  segmentRow(list, "Vibration", &cfg.buzz, levels, feedbackChanged);
  toggleRow(list, "Owl sounds", &cfg.owlSounds, save);
  section(list, "MUSIC");
  toggleRow(list, "Remember what I play", &cfg.musicLog, save);
  confirmButton(list, "Clear history", "Tap again", 0, 0, 304, 46, onClearMusic);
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

static void onLanguage(lv_event_t* e) {
  cfg.lang = (uint8_t)(intptr_t)lv_event_get_user_data(e);
  fontsChoose(cfg.lang);
  settingsSave();
  rebuildPage();
}

static void language(lv_obj_t* list) {
  for (int i = 0; i < LANGS; i++) {
    lv_obj_t* c = card(list, 48);
    lv_obj_set_style_bg_color(c, hex(pal->raised), LV_STATE_PRESSED);
    label(c, langName(i), &owlyFont16, pal->text, 14, 15);  // each in its own words, never translated
    if (cfg.lang == i) lv_obj_align(label(c, LV_SYMBOL_OK, &owlyFont16, SIGNAL, 0, 0), LV_ALIGN_RIGHT_MID, -16, 0);
    pressable(c, onLanguage, i);
  }
}

static void keyboard(lv_obj_t* list) {
  static const char* const styles[] = {"Standard", "Large", ""};
  segmentRow(list, "Keys", &cfg.keypad, styles, save);
  pressable(button(list, "Try it", 0, 0, 304, 46, pal->text, pal->bg),
            [](lv_event_t*) { typeText("Try the keys", "", 40, [](const String&) {}); });
}

static void notifications(lv_obj_t* list) {
  toggleRow(list, "Do Not Disturb", &cfg.quiet, save);
  toggleRow(list, "Hide previews", &cfg.hide, save);
  lv_obj_t* words = card(list, 52);
  label(words, T("Important words") + "  " LV_SYMBOL_EDIT, &owlyFont14, pal->text, 12, 8);
  label(words, storeImportantWords(), &owlyFont12, pal->dim, 12, 29, 280);
  pressable(words, onEditWords);
}

static void battery(lv_obj_t* list) {
  static const char* const savers[] = {"Off", "Auto", "On", "Max", ""};
  segmentRow(list, "Battery saver", &cfg.power, savers, saverChanged);
  infoRow(list, "Battery level", String(batteryPercent()) + "%");
  infoRow(list, "Voltage", String(batteryMillivolts() / 1000.0f, 2) + " V");
  infoRow(list, "Status", cableIn() ? (batteryPercent() >= 100 ? "Charged" : "Charging") : "On battery");
  if (cableIn()) return;
  // What it is drawing this moment, and roughly how long that would last.
  int draw = -batteryMilliamps();
  if (draw < 20) return;
  int minutes = batteryPercent() * board::BATTERY_MAH * 60 / 100 / draw;
  infoRow(list, "Current draw", String(draw) + " mA");
  infoRow(list, "Time remaining", String(minutes / 60) + " h " + String(minutes % 60) + " min");
}

static void onBackup(lv_event_t*) {
  bool done = backupSave();
  toast(done ? "Backed up" : "Not backed up", done ? "Settings, lists and cards" : "Check the card", SIGNAL);
  alert(done ? Alert::Soft : Alert::Normal);
  rebuildPage();
}

static void onRestore(lv_event_t*) {
  if (backupRestore()) esp_restart();
  toast("Not restored", "Check the card", SIGNAL);
}

static void storage(lv_obj_t* list) {
  storageCards(list, nullptr, [](lv_event_t*) { openPage(FILES); });
  navRow(list, Icon::Folder, pal->raised, "Files", "Browse files", [](lv_event_t*) { openPage(FILES); });
  if (!storeReady()) return;
  section(list, "SETTINGS");
  char day[16] = "";
  if (time_t made = backupMade()) {
    struct tm t;
    localtime_r(&made, &t);
    strftime(day, sizeof(day), "%Y-%m-%d", &t);
  }
  navRow(list, Icon::Card, pal->raised, "Back up to the card", backupThere() ? T("Last backup") + " " + day : T("No backup yet"),
         onBackup);
  if (backupThere()) confirmButton(list, "Restore and restart", "Tap again to restore", 0, 0, 304, 46, onRestore);
}

// Who made it. Everyone who helps is in CONTRIBUTORS.md, and the code leads to the project.
static void credits(lv_obj_t* list) {
  lv_obj_t* hero = card(list, 96);
  label(hero, "Made by", &owlyFont12, pal->dim, 16, 12);
  label(hero, "Sumit (vilaksh01)", &owlyFont20, pal->text, 16, 28);
  label(hero, "and everyone who helps", &owlyFont14, pal->dim, 16, 58);
  infoRow(list, "Source", "github.com/vilaksh01/Owly-Bot");
  infoRow(list, "License", "Apache-2.0");
  lv_obj_t* scan = card(list, 176);
  lv_obj_t* plate = box(scan, 76, 10, 152, 152, 0xFFFFFF, 14);
  lv_obj_t* code = lv_qrcode_create(plate);
  lv_qrcode_set_size(code, 136);
  lv_qrcode_set_dark_color(code, hex(0x000000));
  lv_qrcode_set_light_color(code, hex(0xFFFFFF));
  const char* link = OWLY_REPO;
  lv_qrcode_update(code, link, strlen(link));
  lv_obj_center(code);
}

static void about(lv_obj_t* list) {
  lv_obj_t* hero = card(list, 96);
  iconTile(hero, 16, 16, 64, SIGNAL, Icon::Owl);
  dotLabel(hero, "OWLY", 100, 24, 5, pal->text);
  label(hero, T("Version") + " " OWLY_VERSION, &owlyFont14, pal->dim, 100, 66);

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
  infoRow(list, "Clock speed", String(board::speed()) + " MHz");
  infoRow(list, "Flash", String(ESP.getFlashChipSize() / 1048576) + " MB");
  infoRow(list, "External RAM", String((ESP.getPsramSize() + 524288) / 1048576) + " MB");
  infoRow(list, "Free RAM", String(ESP.getFreeHeap() / 1024) + " KB");
  infoRow(list, "Uptime", up >= 60 ? String(up / 60) + " h " + String(up % 60) + " min" : String(up) + " min");
  section(list, "SOFTWARE");
  infoRow(list, "License", "Apache-2.0");
  infoRow(list, "Build", OWLY_BUILD);
  infoRow(list, "Build date", __DATE__);
  infoRow(list, "Operating system", String("FreeRTOS ") + tskKERNEL_VERSION_NUMBER);
  infoRow(list, "Graphics", String("LVGL ") + lv_version_major() + "." + lv_version_minor() + "." + lv_version_patch());
  navRow(list, Icon::Heart, SIGNAL, "Credits", "Sumit", onOpen, CREDITS);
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
    case SETCLOCK: timeByHand(list, [] { section_ = DATETIME; rebuildPage(scrolledTo[DATETIME]); }); break;
    case APPLIST: programsPage(list); break;
    case FACTORY: factoryPage(list); break;
    case KEYBOARD: keyboard(list); break;
    case LANGUAGE: language(list); break;
    case CREDITS: credits(list); break;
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
             : section_ == FACTORY || section_ == CREDITS     ? ABOUT
                                                              : ROOT;
  rebuildPage(scrolledTo[section_]);  // back where you were, not at the top
  return true;
}
static void enter() {
  section_ = ROOT;
  memset(scrolledTo, 0, sizeof(scrolledTo));
  wallRescan();  // pictures may have been added since
}

void settingsOpenClock() {
  goTo(SETCLOCK);
}

const App settingsApp = {"Settings", build, nullptr, action, back, enter, false};
