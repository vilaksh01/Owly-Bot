// SPDX-License-Identifier: Apache-2.0
// Now playing, and a remote for whatever is connected. The order of the buttons is the one on
// every player: quieter, previous, play, next, louder.
#include "apps/apps.h"
#include "net/ble.h"
#include "core/media.h"
#include "core/settings.h"
#include "core/state.h"
#include "ui/ui_kit.h"
#include "ui/fonts.h"

static lv_obj_t *disc, *bar, *gone, *togo;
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
  float cx = (a.x1 + a.x2) / 2.0f, cy = (a.y1 + a.y2) / 2.0f;
  uint32_t hash = 2166136261u;
  for (char c : mine ? np.title : String()) hash = (hash ^ (uint8_t)c) * 16777619u;
  lv_color_t tint = lv_color_hsv_to_rgb(hash % 360, 72, 96);
  uint32_t colour = mine ? (tint.red << 16 | tint.green << 8 | tint.blue) : SIGNAL;
  float turn = mine && mediaPlaying() ? millis() / 1400.0f : 0;
  shape(l, cx, cy, 100, 100, 0x151518);
  for (int ring = 0; ring < 3; ring++) {
    float r = 45 - ring * 6;
    for (int k = 0; k < 5; k++) {
      float angle = turn + ring * 0.9f + k * 1.2566f;
      shape(l, cx + cosf(angle) * r, cy + sinf(angle) * r, 4, 4, 0x45464C);
    }
  }
  shape(l, cx, cy, 52, 52, colour);
  shape(l, cx + cosf(turn) * 15, cy + sinf(turn) * 15, 7, 7, 0xFFFFFF);
  shape(l, cx, cy, 10, 10, 0x151518);
}

static void round_(lv_obj_t* scr, int cx, int cy, int size, const char* symbol, uint32_t fill, uint32_t ink,
                   lv_event_cb_t tapped, intptr_t data = 0) {
  lv_obj_t* b = box(scr, cx - size / 2, cy - size / 2, size, size, fill, size / 2);
  lv_obj_center(label(b, symbol, size > 60 ? &owlyFont20 : &owlyFont16, ink, 0, 0));
  lv_obj_set_ext_click_area(b, 3);
  pressable(b, tapped, data);
}

static String clockOf(float seconds) {
  int s = max(0, (int)seconds);
  char t[12];
  snprintf(t, sizeof(t), "%d:%02d", s / 60, s % 60);
  return t;
}

static void progress() {
  if (!bar) return;
  float at = mediaElapsed();
  lv_bar_set_value(bar, (int)(at / np.duration * 1000), LV_ANIM_OFF);
  lv_label_set_text(gone, clockOf(at).c_str());
  lv_label_set_text(togo, ("-" + clockOf(np.duration - at)).c_str());
}

static void build(lv_obj_t* scr) {
  disc = bar = nullptr;
  const Device* target = nullptr;
  int count = 0;
  for (auto& d : st.devices) {
    count += d.used;
    if (d.used && d.conn == st.target) target = &d;
  }
  if (!count) {
    iconTile(scr, 128, 66, 64, pal->raised, Icon::Remote);
    lv_obj_align(label(scr, "Nothing connected", &owlyFont20, pal->text, 0, 0), LV_ALIGN_CENTER, 0, 34);
    pressable(button(scr, "Pair a device", 60, BOTTOM - KEY_H, 200, KEY_H, pal->accent, PAPER), onPair);
    return;
  }

  mine = mediaKnown() && np.conn == st.target;
  bool known = mine;
  disc = box(scr, 10, 32, 100, 100, pal->bg, 50);
  lv_obj_add_event_cb(disc, drawDisc, LV_EVENT_DRAW_MAIN_END, nullptr);

  // Only the iPhone, or a computer running the bridge, can say what it is playing.
  String title = known ? np.title : target ? target->name : String("Media");
  bool silent = target && !target->phone && !target->bridge;  // a computer cannot say what it plays by itself
  String under = known  ? (np.artist.length() ? np.artist : np.app)
                 : silent ? String("Titles need the Owly bridge")
                         : String("Play, skip and volume");
  marquee(label(scr, title, &owlyFont20, pal->text, 120, 36, 190));
  marquee(label(scr, under, &owlyFont14, pal->dim, 120, 64, 190));

  // which device the buttons go to, and the extras a computer offers
  bool bridge = target && target->bridge;
  lv_obj_t* chip = box(scr, 118, 90, bridge ? 70 : 148, 40, pal->card, 20);
  String who = target ? target->name : String("Choose");
  if (count > 1) who = String(LV_SYMBOL_REFRESH " ") + who;  // tapping moves on to the next device
  lv_obj_t* name = label(chip, who, &owlyFont12, pal->text, 0, 0, bridge ? 52 : 128);
  lv_obj_align(name, LV_ALIGN_CENTER, 0, 0);
  pressable(chip, count > 1 ? onNextDevice : onDevices);
  if (bridge) {
    round_(scr, 212, 110, 40, LV_SYMBOL_POWER, pal->card, pal->text, onLock);
    round_(scr, 254, 110, 40, LV_SYMBOL_KEYBOARD, pal->card, pal->text, onSendText);
  }
  round_(scr, 296, 110, 40, LV_SYMBOL_MUTE, pal->card, pal->text, onMedia, 0xE2);

  bool room = target && !target->phone && !(known && np.duration > 1);  // no progress bar to show
  if (room && !bridge) {  // apps every desktop opens from a media keyboard, with nothing installed
    static const struct {
      const char* name;
      uint16_t usage;  // HID "consumer control": mail, calculator, files, search, browser
    } launch[] = {{"Mail", 0x18A}, {"Calc", 0x192}, {"Files", 0x194}, {"Search", 0x221}, {"Web", 0x223}};
    static const int16_t at[] = {6, 64, 122, 184, 260}, wide[] = {54, 54, 58, 72, 54};  // to fit their words
    for (int i = 0; i < 5; i++)
      pressable(button(scr, launch[i].name, at[i], 132, wide[i], 30, pal->card, pal->text), onMedia, launch[i].usage);
  } else if (room) {
    pressable(button(scr, "Shortcuts", 60, 132, 200, 30, pal->card, pal->text),
              [](lv_event_t*) { agentsOpenDeck(); });
  }

  if (known && np.duration > 1) {
    bar = lv_bar_create(scr);
    lv_obj_set_pos(bar, 14, 141);
    lv_obj_set_size(bar, 292, 6);
    lv_bar_set_range(bar, 0, 1000);
    lv_obj_set_style_bg_color(bar, hex(pal->raised), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(bar, hex(SIGNAL), LV_PART_INDICATOR);
    gone = label(scr, "", &owlyFont12, pal->dim, 14, 152);
    togo = label(scr, "", &owlyFont12, pal->dim, 0, 0);
    lv_obj_align(togo, LV_ALIGN_TOP_RIGHT, -14, 152);
    progress();
  }

  const int row = BOTTOM - 32;  // the middle of the transport keys
  round_(scr, 32, row, 44, LV_SYMBOL_VOLUME_MID, pal->card, pal->text, onMedia, 0xEA);
  round_(scr, 90, row, 50, LV_SYMBOL_PREV, pal->card, pal->text, onMedia, 0xB6);
  round_(scr, 160, row, 64, known && mediaPlaying() ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY, SIGNAL, 0xFFFFFF, onMedia, 0xCD);
  round_(scr, 230, row, 50, LV_SYMBOL_NEXT, pal->card, pal->text, onMedia, 0xB5);
  round_(scr, 288, row, 44, LV_SYMBOL_VOLUME_MAX, pal->card, pal->text, onMedia, 0xE9);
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

const App remoteApp = {"Playing", build, tick, action, nullptr, nullptr, true};
