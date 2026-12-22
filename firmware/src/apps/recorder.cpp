// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Voice notes: record, list, listen, delete.
#include <SD.h>

#include <algorithm>
#include <vector>

#include "apps/apps.h"
#include "hal/fx.h"
#include "hal/recorder.h"
#include "core/state.h"
#include "core/store.h"
#include "ui/ui_kit.h"
#include "ui/fonts.h"

static bool listening = false;  // the player is showing
static String chosen;
static lv_obj_t *timer, *meter, *progress, *position, *playLabel;
static uint8_t history[48];
static bool wasRecording = false;

static String clockOf(uint32_t ms) {
  uint32_t s = ms / 1000;
  char t[12];
  if (s >= 3600)
    snprintf(t, sizeof(t), "%u:%02u:%02u", (unsigned)(s / 3600), (unsigned)(s / 60 % 60), (unsigned)(s % 60));
  else
    snprintf(t, sizeof(t), "%02u:%02u", (unsigned)(s / 60), (unsigned)(s % 60));
  return t;
}

// "2026-12-20_14-05-33.wav" reads better as "20/12  14:05".
static String title(const String& path) {
  String name = path.substring(path.lastIndexOf('/') + 1);
  if (name.length() >= 23 && name[4] == '-' && name[10] == '_')
    return name.substring(8, 10) + "/" + name.substring(5, 7) + "  " + name.substring(11, 13) + ":" +
           name.substring(14, 16);
  return name.substring(0, name.lastIndexOf('.'));
}

static void record(lv_event_t*) {
  if (!recStart()) toast("Could not record", recError(), SIGNAL);
  memset(history, 0, sizeof(history));
  rebuildPage();
}
static void stop(lv_event_t*) {
  recStop();
  rebuildPage();
}
static void pause(lv_event_t*) {
  recTogglePause();
  rebuildPage();
}

static void listen(const String& path) {
  chosen = path;
  listening = true;
  if (!playStart(path)) toast("Cannot play this file", "Only 16-bit WAV", SIGNAL);
}

static std::vector<String> notes;
static void onOpenNote(lv_event_t* e) {
  listen(notes[(int)(intptr_t)lv_event_get_user_data(e)]);
  rebuildPage();
}

static void onPlayPause(lv_event_t*) {
  if (playActive()) playTogglePause();
  else playStart(chosen);
  rebuildPage();
}

static void onDelete(lv_event_t*) {
  playStop();
  SD.remove(chosen);
  listening = false;
  toast("Deleted", title(chosen), SIGNAL);
  rebuildPage();
}

static void drawMeter(lv_event_t* e) {
  lv_layer_t* l = lv_event_get_layer(e);
  lv_area_t a;
  lv_obj_get_coords(lv_event_get_target_obj(e), &a);
  float mid = (a.y1 + a.y2) / 2.0f;
  for (int i = 0; i < 48; i++) {
    float h = 4 + history[i] * 0.22f;
    shape(l, a.x1 + 4 + i * 6.2f, mid, 4, h, i > 43 ? SIGNAL : pal->text, 2);
  }
}

static void drawRecordButton(lv_event_t* e) {
  lv_area_t a;
  lv_obj_get_coords(lv_event_get_target_obj(e), &a);
  float cx = (a.x1 + a.x2 + 1) / 2.0f, cy = (a.y1 + a.y2 + 1) / 2.0f;
  drawIcon(lv_event_get_layer(e), Icon::Mic, cx, cy, 1.5f, PAPER, SIGNAL);
}

static void recording(lv_obj_t* scr) {
  String t = clockOf(recMillis());
  float pitch = 7;
  timer = dotLabel(scr, t, (320 - dotWidth(t, pitch)) / 2, 42, pitch, recPaused() ? pal->dim : pal->text);
  meter = box(scr, 10, 100, 300, 76, pal->card, 20);
  lv_obj_add_event_cb(meter, drawMeter, LV_EVENT_DRAW_MAIN_END, nullptr);
  pressable(button(scr, recPaused() ? LV_SYMBOL_PLAY "  Resume" : LV_SYMBOL_PAUSE "  Pause", 8, BOTTOM - 46, 148, 46,
                   pal->raised, pal->text),
            pause);
  pressable(button(scr, LV_SYMBOL_STOP "  Stop", 164, BOTTOM - 46, 148, 46, SIGNAL, PAPER), stop);
}

static void player(lv_obj_t* scr) {
  label(scr, title(chosen), &owlyFont20, pal->text, 16, 40, 290);
  File f = SD.open(chosen);
  uint32_t total = f ? wavMillis(f.size()) : 0;
  f.close();
  label(scr, clockOf(total), &owlyFont12, pal->dim, 16, 68);
  box(scr, 16, 104, 288, 10, pal->raised, 5);
  progress = box(scr, 16, 104, max<int>(10, 288 * playProgress()), 10, SIGNAL, 5);
  position = label(scr, clockOf(total * playProgress()), &owlyFont12, pal->dim, 16, 122);
  lv_obj_t* play = box(scr, 124, 134, 72, 50, pal->text, 25);
  playLabel = label(play, playActive() && !playPaused() ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY, &owlyFont20,
                    pal->bg, 0, 0);
  lv_obj_center(playLabel);
  pressable(play, onPlayPause);
  confirmButton(scr, LV_SYMBOL_TRASH "  Delete", "Tap again", 60, BOTTOM - 42, 200, 42, onDelete);
}

static void overview(lv_obj_t* scr) {
  lv_obj_t* b = box(scr, 8, 32, 304, 66, pal->card, 33);
  lv_obj_t* dot = box(b, 6, 6, 54, 54, SIGNAL, LV_RADIUS_CIRCLE);
  lv_obj_add_event_cb(dot, drawRecordButton, LV_EVENT_DRAW_MAIN_END, nullptr);
  label(b, "New voice note", &owlyFont16, pal->text, 74, 24);
  pressable(b, record);

  notes.clear();
  std::vector<uint32_t> sizes;
  if (storeReady()) {
    File dir = SD.open("/owly/notes");
    std::vector<std::pair<String, uint32_t>> found;
    for (File f = dir ? dir.openNextFile() : File(); f && found.size() < 200; f = dir.openNextFile()) {
      String name = f.name();
      if (!f.isDirectory() && name.endsWith(".wav"))
        found.push_back({"/owly/notes/" + name.substring(name.lastIndexOf('/') + 1), (uint32_t)f.size()});
    }
    std::sort(found.begin(), found.end(),
              [](const std::pair<String, uint32_t>& x, const std::pair<String, uint32_t>& y) { return x.first > y.first; });
    for (size_t i = 0; i < found.size() && i < 40; i++) {  // the newest
      notes.push_back(found[i].first);
      sizes.push_back(found[i].second);
    }
  }
  if (notes.empty()) {
    lv_obj_align(label(scr, storeReady() ? "No notes yet" : "No SD card", &owlyFont16, pal->dim, 0, 0),
                 LV_ALIGN_TOP_MID, 0, 152);
    return;
  }
  lv_obj_t* list = makeList(scr, 104, 136);
  for (size_t i = 0; i < notes.size(); i++) {
    lv_obj_t* c = card(list, 46);
    iconTile(c, 8, 7, 32, pal->raised, Icon::Wave);
    label(c, title(notes[i]), &owlyFont14, pal->text, 50, 15, 180);
    lv_obj_align(label(c, clockOf(wavMillis(sizes[i])), &owlyFont12, pal->dim, 0, 0), LV_ALIGN_RIGHT_MID,
                 -14, 0);
    pressable(c, onOpenNote, i);
  }
}

static void build(lv_obj_t* scr) {
  timer = meter = progress = position = playLabel = nullptr;
  wasRecording = recActive();
  if (recActive()) recording(scr);
  else if (listening) player(scr);
  else overview(scr);
}

static void tick(uint32_t now) {
  static uint32_t last = 0;
  if (now - last < 60) return;
  last = now;
  if (recActive() != wasRecording) {
    rebuildPage();
    return;
  }
  if (recActive()) {
    if (!recPaused()) {
      memmove(history, history + 1, sizeof(history) - 1);
      history[47] = recLevel();
      lv_obj_invalidate(meter);
    }
    if (timer) dotSet(timer, clockOf(recMillis()));
    stayAwake();
  } else if (listening && progress) {
    if (playActive() && !playPaused()) {
      lv_obj_set_width(progress, max<int>(10, 288 * playProgress()));
      lv_label_set_text(position, clockOf(playTotalMillis() * playProgress()).c_str());
      stayAwake();
    } else if (!playActive() && playLabel) {
      lv_label_set_text(playLabel, LV_SYMBOL_PLAY);
    }
  }
}

static void action() {
  if (recActive()) stop(nullptr);
  else if (listening) onPlayPause(nullptr);
  else record(nullptr);
}

static bool back() {
  if (!listening) return false;
  playStop();
  listening = false;
  return true;
}
static void enter() {
  playStop();
  listening = false;
}

void filesPlayRecording(const String& path) {
  openPage(RECORDER);
  listen(path);
}

const App recorderApp = {"Recorder", build, tick, action, back, enter, false};
