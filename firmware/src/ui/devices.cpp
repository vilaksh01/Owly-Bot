// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// What is connected, pairing something new, and the pairing code.
#include <lvgl.h>

#include "core/state.h"
#include "net/ble.h"
#include "services/play.h"
#include "ui/fonts.h"
#include "ui/shell.h"
#include "ui/ui.h"
#include "ui/ui_kit.h"

static lv_obj_t *sheet, *pairLayer, *codeLayer;
static bool sheetStale = false;

void pairingClose() {
  if (!pairLayer) return;
  lv_obj_delete_async(pairLayer);
  pairLayer = nullptr;
  blePairing(false);
  st.rebuild = true;
}
static void onPairDone(lv_event_t*) { pairingClose(); }

void showPairing() {
  if (playModeActive()) return;
  bleAcceptAll();
  if (pairLayer) return;
  blePairing(true);
  pairLayer = box(lv_layer_top(), 0, 0, 320, 240, pal->bg, 0);
  lv_obj_set_clickable(pairLayer, true);
  label(pairLayer, LV_SYMBOL_BLUETOOTH "  Pair a device", &owlyFont20, pal->text, 16, 14);
  label(pairLayer, bleFull() ? "Disconnect a device first" : "Choose in Bluetooth settings", &owlyFont14,
        pal->dim, 16, 58);
  if (!bleFull()) label(pairLayer, bleName(), &lv_font_montserrat_48, pal->accent, 16, 100);
  pressable(button(pairLayer, "Done", 8, BOTTOM - KEY_H, 304, KEY_H, pal->raised, pal->text), onPairDone);
}

void devicesClose() {
  if (!sheet) return;
  lv_obj_delete_async(sheet);
  sheet = nullptr;
  st.rebuild = true;
}

static void onCloseSheet(lv_event_t*) { devicesClose(); }
static void onPairNew(lv_event_t*) { showPairing(); }
static void onDisconnectAll(lv_event_t*) {
  bleDisconnectAll();
  sheetStale = true;
}
static void onSheetDrop(lv_event_t* e) {
  bleDisconnect((uint16_t)(intptr_t)lv_event_get_user_data(e), false);
  sheetStale = true;
}
static void onControl(lv_event_t* e) {
  st.target = (uint16_t)(intptr_t)lv_event_get_user_data(e);
  devicesClose();
  openPage(REMOTE);
}
static void onAllow(lv_event_t* e) {
  bleAllow((int)(intptr_t)lv_event_get_user_data(e));
  sheetStale = true;
}

static lv_obj_t* sheetRow(lv_obj_t* rows, const String& name, const String& kind, uint32_t ink) {
  lv_obj_t* c = card(rows, 52);
  label(c, name, &owlyFont16, ink, 12, 7, 112);
  label(c, kind, &owlyFont12, pal->dim, 12, 30, 112);
  return c;
}

static void fillSheet() {
  sheetStale = false;
  lv_obj_clean(sheet);
  backBar(sheet, "Devices", onCloseSheet);

  lv_obj_t* rows = makeList(sheet, 34, 152);
  int here = 0;
  for (auto& d : st.devices) {
    if (!d.used) continue;
    here++;
    String kind = d.phone ? "messages" : d.bridge ? "agents" : "";
    if (d.media) kind += kind.length() ? " + media" : "media";
    lv_obj_t* c = sheetRow(rows, d.name, "", pal->text);
    signalBars(c, 12, 31, bleRssi(d.conn));
    label(c, kind.length() ? kind : String("connected"), &owlyFont12, pal->dim, 34, 30, 92);
    // A phone is controlled like any computer: its music and volume.
    pressable(button(c, "Control", 130, 5, 112, 42, pal->text, pal->bg), onControl, d.conn);
    lv_obj_t* drop = confirmButton(c, LV_SYMBOL_CLOSE, "Sure?", 248, 5, 50, 42, onSheetDrop, d.conn);
    lv_obj_set_style_bg_color(drop, hex(pal->raised), 0);
  }
  for (int i = 0; i < bleAway(); i++) {
    lv_obj_t* c = sheetRow(rows, bleAwayName(i), "disconnected", pal->dim);
    pressable(button(c, "Reconnect", 186, 5, 112, 42, pal->raised, pal->text), onAllow, i);
  }
  if (!here && !bleAway()) label(card(rows, 52), "Nothing connected", &owlyFont16, pal->dim, 12, 16);

  if (here) confirmButton(sheet, "Disconnect all", "Tap again", 8, 192, 148, 42, onDisconnectAll);
  pressable(button(sheet, LV_SYMBOL_PLUS "  Pair new", here ? 164 : 8, BOTTOM - 42, here ? 148 : 304, 42, pal->accent, PAPER),
            onPairNew);
}

void showDevices() {
  if (sheet || playModeActive()) return;
  sheet = box(lv_layer_top(), 0, 0, 320, 240, pal->bg, 0);
  lv_obj_set_clickable(sheet, true);
  fillSheet();
}

bool devicesOpen() { return sheet; }
bool pairingOpen() { return pairLayer; }
void devicesPoll(bool changed) {
  sheetStale |= changed;
  if (sheet && sheetStale) fillSheet();
}

// The code to type on the phone or computer that is pairing.
void passkeyPoll() {
  static uint32_t shown = 0;
  uint32_t code = blePasskey();
  if (code == shown) return;
  shown = code;
  if (codeLayer) lv_obj_delete(codeLayer);
  codeLayer = nullptr;
  if (!code) return;
  uiWake();
  codeLayer = box(lv_layer_top(), 0, 0, 320, 240, pal->bg, 0);
  lv_obj_align(label(codeLayer, LV_SYMBOL_BLUETOOTH "  Pairing code", &owlyFont20, pal->text, 0, 0),
               LV_ALIGN_CENTER, 0, -56);
  lv_obj_align(label(codeLayer, String(code), &lv_font_montserrat_48, pal->accent, 0, 0), LV_ALIGN_CENTER, 0, 0);
}

bool passkeyOpen() { return codeLayer; }
