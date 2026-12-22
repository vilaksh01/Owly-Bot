// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Wi-Fi: a hotspot or your own network, and the address of the control page as a QR code.
#include "apps/apps.h"
#include "net/net.h"
#include "core/state.h"
#include "ui/ui_kit.h"
#include "ui/fonts.h"

static bool showPage = false;
static String picked, managing;  // managing: the saved network being edited
static int seenScan = -2;
static bool seenOnline = false;

static void onHotspot(lv_event_t*) {
  netHotspot();
  showPage = false;
  rebuildPage();
}
static void onScan(lv_event_t*) {
  managing = "";
  netScan();
  seenScan = -2;
  rebuildPage();
}
static void onOff(lv_event_t*) {
  netOff();
  seenScan = -2;
  netScan();  // back to the list
  rebuildPage();
}
static void onFlip(lv_event_t*) {
  showPage = !showPage;
  rebuildPage();
}
static void gotPassword(const String& pass) {
  netSave(picked, pass);
  managing = "";
  netJoin(picked);
  rebuildPage();
}
static void askPassword(const String& name) {
  picked = name;
  typeText(("Password for " + name).substring(0, 34).c_str(), "", 63, gotPassword);
}
static void onManage(lv_event_t* e) {
  int i = (int)(intptr_t)lv_event_get_user_data(e);
  managing = netKnownName(i);
  rebuildPage();
}
static void onManageCurrent(lv_event_t*) {
  managing = netName();
  rebuildPage();
}
static void onNewPassword(lv_event_t*) { askPassword(managing); }
static void onBack(lv_event_t*) {
  managing = "";
  if (netMode() == NetMode::Off) netScan();
  rebuildPage();
}
static void onJoinManaged(lv_event_t*) {
  String name = managing;
  managing = "";
  netJoin(name);
  rebuildPage();
}
static void onForgetManaged(lv_event_t*) {
  String name = managing;
  managing = "";
  if (netMode() == NetMode::Station && netName() == name) netOff();
  netForget(name);
  toast("Wi-Fi", "Forgot " + name, SIGNAL);
  if (netMode() == NetMode::Off) netScan();
  rebuildPage();
}
static void onPickNetwork(lv_event_t* e) {
  int i = (int)(intptr_t)lv_event_get_user_data(e);
  picked = netScanName(i);
  if (netKnown(picked)) {
    netJoin(picked);
  } else if (netScanLocked(i)) {
    askPassword(picked);
    return;
  } else {
    netSave(picked, "");
    netJoin(picked);
  }
  rebuildPage();
}

static void editButton(lv_obj_t* c, const String& name) {
  int at = 0;
  while (at < netKnownCount() && netKnownName(at) != name) at++;
  lv_obj_t* b = button(c, LV_SYMBOL_EDIT, 242, 4, 56, 38, pal->raised, pal->text);
  pressable(b, onManage, at);
}

// One remembered network: join it, give it a new password, or forget it.
static void manage(lv_obj_t* scr) {
  label(scr, managing, &owlyFont20, pal->text, 14, 34, 292);
  bool refused = netFailed() == managing;
  label(scr, refused ? netProblem() : "Saved on this Owly", &owlyFont12, refused ? pal->accent : pal->dim,
        14, 62);
  pressable(button(scr, "Change password", 8, 84, 304, 44, refused ? SIGNAL : pal->card,
                   refused ? 0xFFFFFF : pal->text),
            onNewPassword);
  confirmButton(scr, "Forget this network", "Tap again to forget", 8, 136, 304, 44, onForgetManaged);
  bool connected = netOnline() && netName() == managing;
  pressable(button(scr, "Back", 8, BOTTOM - 42, connected ? 304 : 148, 42, pal->raised, pal->text), onBack);
  if (!connected) pressable(button(scr, "Join", 164, BOTTOM - 42, 148, 42, pal->card, pal->text), onJoinManaged);
}

// Off: the networks around you, the ones Owly remembers first, and the hotspot on top.
static void chooser(lv_obj_t* scr) {
  int n = netScanCount();
  seenScan = n;
  lv_obj_t* list = makeList(scr);
  lv_obj_t* hot = card(list, 50);
  lv_obj_set_style_bg_color(hot, hex(SIGNAL), 0);
  label(hot, LV_SYMBOL_WIFI "  Start hotspot", &owlyFont16, 0xFFFFFF, 16, 15);
  pressable(hot, onHotspot);
  if (strlen(netProblem())) label(card(list, 30), netProblem(), &owlyFont12, pal->accent, 12, 8);
  if (n < 0) {
    label(card(list, 46), "Looking for networks...", &owlyFont14, pal->dim, 14, 15);
    return;
  }
  for (int known = 1; known >= 0; known--)
    for (int i = 0; i < n && i < 16; i++) {
      String name = netScanName(i);
      if (!name.length() || netKnown(name) != (bool)known) continue;
      lv_obj_t* c = card(list, 46);
      label(c, name, &owlyFont16, known ? SIGNAL : pal->text, 14, 13, 224);
      pressable(c, onPickNetwork, i);
      if (known)
        editButton(c, name);
      else
        lv_obj_align(label(c, netScanLocked(i) ? LV_SYMBOL_RIGHT : "open", &owlyFont12, pal->dim, 0, 0),
                     LV_ALIGN_RIGHT_MID, -14, 0);
    }
  for (int k = 0; k < netKnownCount(); k++) {  // remembered but not in range: still editable
    String name = netKnownName(k);
    bool seen = false;
    for (int i = 0; i < n; i++) seen = seen || netScanName(i) == name;
    if (seen) continue;
    lv_obj_t* c = card(list, 46);
    label(c, name, &owlyFont16, pal->dim, 14, 6, 224);
    label(c, "saved, not nearby", &owlyFont12, pal->dim, 14, 27);
    pressable(c, onManage, k);
    editButton(c, name);
  }
  pressable(button(list, "Scan again", 0, 0, 304, 44, pal->raised, pal->text), onScan);
}

static void qr(lv_obj_t* parent, const String& text) {
  lv_obj_t* plate = box(parent, 8, 30, 148, 148, 0xFFFFFF, 18);
  lv_obj_t* code = lv_qrcode_create(plate);
  lv_qrcode_set_size(code, 128);
  lv_qrcode_set_dark_color(code, hex(0x000000));
  lv_qrcode_set_light_color(code, hex(0xFFFFFF));
  lv_qrcode_update(code, text.c_str(), text.length());
  lv_obj_center(code);
}

static void fact(lv_obj_t* scr, int y, const char* key, const String& value, const lv_font_t* font) {
  label(scr, key, &owlyFont12, pal->dim, 168, y);
  label(scr, value, font, pal->text, 168, y + 15, 146);
}

static void build(lv_obj_t* scr) {
  NetMode mode = netMode();
  seenOnline = netOnline();
  if (managing.length()) return manage(scr);
  if (mode == NetMode::Off) return chooser(scr);
  if (mode == NetMode::Station && !netOnline()) {
    lv_obj_t* spin = lv_spinner_create(scr);
    lv_obj_set_size(spin, 54, 54);
    lv_obj_align(spin, LV_ALIGN_CENTER, 0, -26);
    lv_obj_set_style_arc_color(spin, hex(pal->raised), LV_PART_MAIN);
    lv_obj_set_style_arc_color(spin, hex(SIGNAL), LV_PART_INDICATOR);
    lv_obj_align(label(scr, "Joining " + netName(), &owlyFont16, pal->text, 0, 0), LV_ALIGN_CENTER, 0, 34);
    pressable(button(scr, "Cancel", 100, BOTTOM - 42, 120, 42, pal->raised, pal->text), onOff);
    return;
  }

  bool hotspot = mode == NetMode::Hotspot, page = showPage || !hotspot;
  String url = "http://" + netAddress() + "/";
  qr(scr, page ? url + "#" + netPin() : "WIFI:T:WPA;S:" + netName() + ";P:" + netKey() + ";;");
  if (page) {
    fact(scr, 28, "Scan, or open", netAddress(), &owlyFont16);
    fact(scr, 66, "Or by name", netWebName(), &owlyFont14);
    fact(scr, 104, "PIN", netPin(), &owlyFont20);
    fact(scr, 146, "Network", netName(), &owlyFont14);
  } else {
    fact(scr, 30, "1. Scan to join", netName(), &owlyFont16);
    fact(scr, 76, "Password", netKey(), &owlyFont16);
    fact(scr, 128, "2. Then", "open the page", &owlyFont14);
  }
  if (hotspot) {
    pressable(button(scr, page ? "Join code" : "Web PIN", 8, BOTTOM - 42, 148, 42, SIGNAL, 0xFFFFFF), onFlip);
    pressable(button(scr, "Turn off", 164, BOTTOM - 42, 148, 42, pal->card, pal->text), onOff);
  } else {
    pressable(button(scr, "This network", 8, BOTTOM - 42, 148, 42, pal->raised, pal->text), onManageCurrent);
    pressable(button(scr, "Turn off", 164, BOTTOM - 42, 148, 42, pal->card, pal->text), onOff);
  }
}

static void tick(uint32_t) {
  if (netMode() == NetMode::Off && netFailed().length() && managing != netFailed()) {
    static String shown;
    if (shown != netFailed() + netProblem()) {  // open it once, on the failure
      shown = netFailed() + netProblem();
      managing = netFailed();
      rebuildPage();
    }
  }
  if (managing.length()) return;
  if (netMode() == NetMode::Off) {
    if (netScanCount() >= 0) stayAwake();
    if (netScanCount() != seenScan) rebuildPage();
  } else if (netOnline() != seenOnline) {
    rebuildPage();
  }
}

static void action() {  // the quick switch: hotspot on, or whatever is on off
  if (netMode() == NetMode::Off) onHotspot(nullptr);
  else onOff(nullptr);
}
static void enter() {
  showPage = false;
  seenScan = -2;
  managing = "";
  if (netMode() == NetMode::Off) netScan(netFailed().length());
}

const App wifiApp = {"Wi-Fi", build, tick, action, nullptr, enter, false};
