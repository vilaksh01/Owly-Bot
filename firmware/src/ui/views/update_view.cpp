// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// New firmware has arrived and waits for your tap.
#include <lvgl.h>

#include "core/state.h"
#include "hal/ota.h"
#include "ui/fonts.h"
#include "ui/views/quick.h"
#include "services/switch_off.h"
#include "ui/shell.h"
#include "ui/ui.h"
#include "ui/ui_kit.h"

static lv_obj_t* updateLayer;

static void onInstall(lv_event_t*) {
  if (updateInstall()) powerOffNow(true);
}
static void onNotNow(lv_event_t*) { updateDiscard(); }

void updatePoll() {
  if (updateRepaint()) {
    uiWake();
    lv_obj_invalidate(lv_screen_active());
    lv_obj_invalidate(lv_layer_top());
    if (updateProblem().length()) toast("Update not installed", updateProblem(), SIGNAL);
  }
  if (!updateWaiting()) {
    if (updateLayer) lv_obj_delete(updateLayer);
    updateLayer = nullptr;
    return;
  }
  stayAwake();
  if (updateLayer) return;
  uiWake();
  quickClose();
  updateLayer = box(lv_layer_top(), 0, 0, 320, 240, pal->bg, 0);
  lv_obj_set_clickable(updateLayer, true);
  iconTile(updateLayer, 128, 24, 64, SIGNAL, Icon::Owl);
  lv_obj_align(label(updateLayer, "Update received", &owlyFont20, pal->text, 0, 0), LV_ALIGN_TOP_MID, 0, 100);
  lv_obj_align(label(updateLayer, "Install it only if you sent it", &owlyFont14, pal->dim, 0, 0), LV_ALIGN_TOP_MID, 0,
               132);
  pressable(button(updateLayer, "Not now", 10, 176, 146, 54, pal->raised, pal->text), onNotNow);
  pressable(button(updateLayer, "Install", 164, 176, 146, 54, SIGNAL, PAPER), onInstall);
}

bool updateOpen() { return updateLayer; }
