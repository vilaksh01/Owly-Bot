// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Now playing, and a remote for whatever is connected. The order of the buttons is the one on
// every player: quieter, previous, play, next, louder.
#include "apps/apps.h"
#include "core/built_from.h"
#include "net/ble.h"
#include "core/music/media.h"
#include "core/settings.h"
#include "hal/saving.h"
#include "core/state.h"
#include "ui/ui_kit.h"
#include "ui/fonts.h"

static lv_obj_t *disc, *bar;
static Words name, under, gone, togo, playKey;
static BuiltFrom made;  // what the page was built from
static bool mine = false;  // the track shown is on the device the buttons go to

static void onMedia(lv_event_t* e) { bleMedia((uint16_t)(intptr_t)lv_event_get_user_data(e)); }
static void onDevices(lv_event_t*) { showDevices(); }
static void onPair(lv_event_t*) { showPairing(); }
static void onNextDevice(lv_event_t*) {  // the chip steps through what is connected
  int at = -1;
  for (int i = 0; i < MAX_DEVICES; i++)
    if (st.devices[i].used && st.devices[i].conn == st.target) at = i;
  for (int k = 1; k <= MAX_DEVICES; k++) {
    Device& d = st.devices[(at + k) % MAX_DEVICES];
    if (d.used) {
      st.target = d.conn;
      break;
    }
  }
  rebuildPage();
}

static void onVibes(lv_event_t*) {
  cfg.vibes = !cfg.vibes;
  settingsSave();
  rebuildPage();
}
static void onLock(lv_event_t*) {
  bleAction("lock");
  toast("Remote", "Lock sent", SIGNAL);
}
static void sendText(const String& s) {
  if (!s.length()) return;
  bleText(s);
  toast("Sent", "Copied to the clipboard", SIGNAL);
}
static void onSendText(lv_event_t*) { typeText("Send to the computer's clipboard", "", 120, sendText); }

// A record whose colour comes from the track's name; its grooves turn while it plays.
static void drawDisc(lv_event_t* e) {
  lv_layer_t* l = lv_event_get_layer(e);
  lv_area_t a;
  lv_obj_get_coords(lv_event_get_target_obj(e), &a);
  float cx = (a.x1 + a.x2) / 2.0f, cy = (a.y1 + a.y2) / 2.0f, k = (a.x2 - a.x1 + 1) / 100.0f;  // drawn for 100 px
  uint32_t hash = 2166136261u;
  for (char c : mine ? np.title : String()) hash = (hash ^ (uint8_t)c) * 16777619u;
  lv_color_t tint = lv_color_hsv_to_rgb(hash % 360, 72, 96);
  uint32_t colour = mine ? (tint.red << 16 | tint.green << 8 | tint.blue) : SIGNAL;
  float turn = mine && mediaPlaying() ? millis() / 1400.0f : 0;
  shape(l, cx, cy, 100 * k, 100 * k, 0x151518);
  for (int ring = 0; ring < 3; ring++) {
    float r = (45 - ring * 6) * k;
    for (int n = 0; n < 5; n++) {
      float angle = turn + ring * 0.9f + n * 1.2566f;
      shape(l, cx + cosf(angle) * r, cy + sinf(angle) * r, 4 * k, 4 * k, 0x45464C);
    }
  }
  shape(l, cx, cy, 52 * k, 52 * k, colour);
  shape(l, cx + cosf(turn) * 15 * k, cy + sinf(turn) * 15 * k, 7 * k, 7 * k, 0xFFFFFF);
  shape(l, cx, cy, 10 * k, 10 * k, 0x151518);
}

static lv_obj_t* round_(lv_obj_t* scr, int cx, int cy, int size, const char* symbol, uint32_t fill, uint32_t ink,
                   lv_event_cb_t tapped, intptr_t data = 0) {
  lv_obj_t* b = box(scr, cx - size / 2, cy - size / 2, size, size, fill, size / 2);
  lv_obj_t* mark = label(b, symbol, size > 60 ? &owlyFont20 : size < 28 ? &owlyFont12 : &owlyFont16, ink, 0, 0);
  lv_obj_center(mark);
  lv_obj_set_ext_click_area(b, size < 44 ? (44 - size) / 2 : 2);  // a small key still has a 44 px target
  pressable(b, tapped, data);
  return mark;
}

static String clockOf(float seconds) {
  int s = max(0, (int)seconds);
  char t[12];
  snprintf(t, sizeof(t), "%d:%02d", s / 60, s % 60);
  return t;
}

static void showTime(float at) {
  gone.say(clockOf(at));
  togo.say("-" + clockOf(np.duration - at));
}

static void progress() {
  if (!bar || lv_slider_is_dragged(bar)) return;  // a finger on it decides
  float at = mediaElapsed();
  lv_slider_set_value(bar, (int)(at / np.duration * 1000), LV_ANIM_OFF);
  showTime(at);
}

// Drag or tap the bar to jump to that second, on a computer running the bridge.
static void onSeek(lv_event_t* e) {
  float to = lv_slider_get_value(lv_event_get_target_obj(e)) / 1000.0f * np.duration;
  if (lv_event_get_code(e) == LV_EVENT_VALUE_CHANGED) {
    showTime(to);
    return;
  }
  bleSeek(to);
  np.elapsed = to, np.atMs = millis();  // until the player says where it is
}
// An iPhone cannot be told a position: its times jump 15 seconds, in apps that allow it.
static void onSkip(lv_event_t* e) { bleSeek((float)(intptr_t)lv_event_get_user_data(e)); }
static void onMode(lv_event_t* e) {
  bleMode(lv_event_get_user_data(e) != nullptr);
}

static const Device* targetOf(int& count) {
  const Device* target = nullptr;
  count = 0;
  for (auto& d : st.devices) {
    count += d.used;
    if (d.used && d.conn == st.target) target = &d;
  }
  return target;
}
static bool isMine() { return mediaKnown() && np.conn == st.target; }
static String nameText(const Device* target) { return mine ? np.title : target ? target->name : String("Media"); }
static String underText(const Device* target) {
  if (mine) return np.artist.length() ? np.artist : np.app;
  // Only the iPhone, or a computer running the bridge, can say what it is playing.
  bool silent = target && !target->phone && !target->bridge;
  return silent ? "Titles need the Owly bridge" : "Play, skip and volume";
}
static const char* playMark() { return mine && mediaPlaying() ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY; }

// Everything that decides which objects there are. The song, its time and the play key are changed in place.
static BuiltFrom keyOf() {
  int count;
  const Device* target = targetOf(count);
  BuiltFrom k;
  k.number(count).number(target != nullptr).number(cfg.vibes);
  if (target) k.number(target->conn).text(target->name.c_str()).number(target->phone).number(target->bridge);
  bool timed = isMine() && np.duration > 1;
  k.number(timed);
  if (timed) k.number(np.modes).number(np.canShuffle).number(np.canRepeat).number(np.shuffle).number(np.repeat);
  return k;
}

static bool update() {
  if (!(keyOf() == made)) return false;
  if (!disc) return true;  // nothing is connected
  int count;
  const Device* target = targetOf(count);
  bool was = mine;
  mine = isMine();
  bool song = name.say(nameText(target));
  if (song) marquee(name.label);
  if (under.say(underText(target))) marquee(under.label);
  if (playKey.say(playMark()) || song || was != mine) lv_obj_invalidate(disc);
  progress();
  return true;
}

// Which device the buttons go to, and the extras a computer offers.
static void deviceRow(lv_obj_t* scr, const Device* target, int count) {
  bool bridge = target && target->bridge;
  lv_obj_t* chip = box(scr, 120, 80, bridge ? 64 : 140, 40, pal->card, 20);
  String who = target ? target->name : String("Choose");
  if (count > 1) who = String(LV_SYMBOL_REFRESH " ") + who;  // tapping moves on to the next device
  lv_obj_t* chosen = label(chip, who, &owlyFont12, pal->text, 0, 0, bridge ? 48 : 120);
  lv_obj_align(chosen, LV_ALIGN_CENTER, 0, 0);
  pressable(chip, count > 1 ? onNextDevice : onDevices);
  if (bridge) {
    round_(scr, 208, 100, 40, LV_SYMBOL_POWER, pal->card, pal->text, onLock);
    round_(scr, 250, 100, 40, LV_SYMBOL_KEYBOARD, pal->card, pal->text, onSendText);
  }
  round_(scr, 292, 100, 40, LV_SYMBOL_MUTE, pal->card, pal->text, onMedia, 0xE2);
}

// While no progress bar takes the room: what can be opened on a computer.
static void launchRow(lv_obj_t* scr, bool bridge) {
  if (!bridge) {  // apps every desktop opens from a media keyboard, with nothing installed
    static const struct {
      const char* name;
      uint16_t usage;  // HID "consumer control": mail, calculator, files, search, browser
    } launch[] = {{"Mail", 0x18A}, {"Calc", 0x192}, {"Files", 0x194}, {"Search", 0x221}, {"Web", 0x223}};
    static const int16_t at[] = {6, 64, 122, 184, 260}, wide[] = {54, 54, 58, 72, 54};  // to fit their words
    for (int i = 0; i < 5; i++)
      pressable(button(scr, launch[i].name, at[i], 128, wide[i], 36, pal->card, pal->text), onMedia, launch[i].usage);
  } else {
    pressable(button(scr, "Shortcuts", 60, 128, 200, 36, pal->card, pal->text),
              [](lv_event_t*) { agentsOpenDeck(); });
  }
}

// `jump`: a computer can go to any second.
static void progressRow(lv_obj_t* scr, bool jump) {
  // One row, 44 px high: shuffle, the time so far, the bar, the time left, repeat. Each of the two
  // buttons is there only when the player will take it.
  bool shuffle = np.modes && np.canShuffle, repeat = np.modes && np.canRepeat;
  const int middle = 146, left = shuffle ? 58 : 8, right = repeat ? 254 : 312;
  bar = lv_slider_create(scr);
  lv_obj_set_pos(bar, left + 40, middle - 3);
  lv_obj_set_size(bar, right - left - 80, 6);
  lv_slider_set_range(bar, 0, 1000);
  lv_obj_set_style_bg_color(bar, hex(pal->raised), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_bg_color(bar, hex(SIGNAL), LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(bar, hex(SIGNAL), LV_PART_KNOB);
  lv_obj_set_style_pad_all(bar, 4, LV_PART_KNOB);
  lv_obj_set_style_bg_opa(bar, LV_OPA_TRANSP, LV_PART_KNOB);  // the dot shows while a finger is on it
  lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, (uint32_t)LV_PART_KNOB | (uint32_t)LV_STATE_PRESSED);
  if (jump) {
    lv_obj_set_ext_click_area(bar, 14);
    lv_obj_set_gesture_bubble(bar, false);  // dragging is not a swipe
    lv_obj_add_event_cb(bar, onSeek, LV_EVENT_VALUE_CHANGED, nullptr);
    lv_obj_add_event_cb(bar, onSeek, LV_EVENT_RELEASED, nullptr);
  } else {
    lv_obj_set_clickable(bar, false);
  }
  gone.on(label(scr, "", &owlyFont12, pal->dim, left, middle - 7), &owlyFont12, "");
  togo.on(label(scr, "", &owlyFont12, pal->dim, right - 38, middle - 7), &owlyFont12, "");
  if (!jump) {  // an iPhone: tap the times to skip back or forward
    for (lv_obj_t* time : {gone.label, togo.label}) {
      lv_obj_set_ext_click_area(time, 10);
      pressable(time, onSkip, time == gone.label ? -15 : 15);
    }
  }
  progress();
  if (shuffle) round_(scr, 30, middle, 44, LV_SYMBOL_SHUFFLE, np.shuffle ? SIGNAL : pal->card, np.shuffle ? PAPER : pal->dim, onMode, 1);
  if (repeat) {  // lit when on, with a 1 for one song
    round_(scr, 290, middle, 44, LV_SYMBOL_LOOP, np.repeat ? SIGNAL : pal->card, np.repeat ? PAPER : pal->dim, onMode, 0);
    if (np.repeat == 1) label(scr, "1", &owlyFont12, PAPER, 299, 131);
  }
}

static void build(lv_obj_t* scr) {
  disc = bar = nullptr;
  name = under = gone = togo = playKey = Words();
  made = keyOf();
  int count;
  const Device* target = targetOf(count);
  if (!count) {
    iconTile(scr, 128, 66, 64, pal->raised, Icon::Remote);
    lv_obj_align(label(scr, "Nothing connected", &owlyFont20, pal->text, 0, 0), LV_ALIGN_CENTER, 0, 34);
    pressable(button(scr, "Pair a device", 60, BOTTOM - KEY_H, 200, KEY_H, pal->accent, PAPER), onPair);
    return;
  }

  mine = isMine();
  bool known = mine;
  disc = box(scr, 8, 32, 88, 88, pal->bg, 44);
  lv_obj_add_event_cb(disc, drawDisc, LV_EVENT_DRAW_MAIN_END, nullptr);
  // Side lights that dance with the music, and an owl that listens: on or off from here.
  round_(scr, 90, 106, 36, LV_SYMBOL_AUDIO, cfg.vibes ? SIGNAL : pal->card, cfg.vibes ? PAPER : pal->dim, onVibes);

  String title = nameText(target), line = underText(target);
  name.on(marquee(label(scr, title, &owlyFont20, pal->text, 112, 34, 198)), &owlyFont20, title);
  under.on(marquee(label(scr, line, &owlyFont14, pal->dim, 112, 60, 198)), &owlyFont14, line);

  deviceRow(scr, target, count);
  if (known && np.duration > 1) progressRow(scr, target && !target->phone);
  else if (target && !target->phone) launchRow(scr, target->bridge);

  const int row = BOTTOM - 30;  // the middle of the transport keys
  round_(scr, 28, row, 44, LV_SYMBOL_VOLUME_MID, pal->card, pal->text, onMedia, 0xEA);
  round_(scr, 90, row, 48, LV_SYMBOL_PREV, pal->card, pal->text, onMedia, 0xB6);
  playKey.on(round_(scr, 160, row, 60, playMark(), SIGNAL, 0xFFFFFF, onMedia, 0xCD), &owlyFont16, playMark());
  round_(scr, 230, row, 48, LV_SYMBOL_NEXT, pal->card, pal->text, onMedia, 0xB5);
  round_(scr, 292, row, 44, LV_SYMBOL_VOLUME_MAX, pal->card, pal->text, onMedia, 0xE9);
}

static void tick(uint32_t now) {
  static uint32_t turned = 0, counted = 0;
  if (!mine || !mediaPlaying()) return;
  if (disc && now - turned >= (saving() ? 200u : 50u)) {
    turned = now;
    lv_obj_invalidate(disc);
  }
  if (now - counted >= 500) {
    counted = now;
    progress();
  }
}

static void action() { bleMedia(0xCD); }  // play / pause

const App remoteApp = {"Playing", build, tick, action, nullptr, nullptr, true, nullptr, nullptr, 0, 0, update};
