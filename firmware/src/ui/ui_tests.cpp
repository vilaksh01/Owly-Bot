// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Looking at the screen and measuring it over USB, and opening things that otherwise wait for an event.
#include <M5Unified.h>
#include <vector>

#include "core/state.h"
#include "hal/fx.h"
#include "hal/power.h"
#include "ui/display.h"
#include "ui/edge_glow.h"
#include "ui/quick.h"
#include "ui/saver.h"
#include "ui/shell.h"
#include "ui/ui.h"
#include "ui/ui_kit.h"

void uiShowKeyboard() {
  uiWake();
  typeText("Try the keyboard", "", 60, [](const String&) {});
}

void uiShowPanel() {
  uiWake();
  quickOpen();
}

void uiShowCharge() {
  uiWake();
  chargeShow();
  fxCharge(batteryPercent());
}

void uiShowDevices() {
  uiWake();
  showDevices();
}

// Time to draw and send a whole screen, which is what limits animation speed.
void uiBench(Stream& out) {
  uiWake();
  setCpuFrequencyMhz(240);
  screenLight();
  uint32_t t = micros();
  for (int i = 0; i < 20; i++) {
    displayForget();
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(nullptr);
  }
  M5.Display.waitDMA();
  float ms = (micros() - t) / 20000.0f;
  auto bus = static_cast<lgfx::Bus_SPI*>(static_cast<lgfx::Panel_Device*>(M5.Display.getPanel())->getBus());
  out.printf("bench: %.1f ms per full screen (%.0f fps), cpu %u MHz, display bus %u MHz\n", ms, 1000 / ms,
             getCpuFrequencyMhz(), (unsigned)(bus->config().freq_write / 1000000));
  fxShowEdge(edge::Look::Work, SIGNAL, 5000);
  uint32_t now = millis();
  t = micros();
  for (int i = 0; i < 20; i++) edgeGlowPoll(now += 100, true, true);
  out.printf("bench: %.1f ms for a frame of the edge light\n", (micros() - t) / 20000.0f);
  fxShowEdge(edge::Look::None, 0);
  edgeGlowPoll(now + 100, false, true);
  displayForget();
  uint16_t* picture = pageSideBuffer();
  if (!picture) return;
  t = micros();
  for (int i = 0; i < 20; i++) displayAside(picture);
  out.printf("bench: %.1f ms of that is drawing\n", (micros() - t) / 20000.0f);
  // What it takes to open each screen, which is where lag is felt. WIFI would start the radio,
  // PLAY and APPRUN would start something running.
  for (int i = HOME; i < PAGE_COUNT; i++) {
    if (i == WIFI || i == PLAY || i == APPRUN) continue;
    t = micros();
    pageRoot((Page)i);
    displayNow();
    uint32_t opened = (micros() - t) / 1000;
    displayForget();
    t = micros();
    lv_obj_invalidate(lv_screen_active());  // one more full draw: what a scroll or animation costs
    displayNow();
    uint32_t redrawn = (micros() - t) / 1000;
    uint32_t took[2];
    DisplayRows rows = {};
    for (bool all : {true, false}) {  // what a new message or a changed switch costs, sending every row and then not
      if (all) displayForget();
      displayRows();
      t = micros();
      pageRefresh();
      displayNow();
      took[all] = (micros() - t) / 1000;
      rows = displayRows();
    }
    out.printf("bench: %-10s opens in %3u ms, redraws in %3u ms, updates in %3u ms (%3u sending all), %u of %u rows\n",
               pageTitle(i), (unsigned)opened, (unsigned)redrawn, (unsigned)took[0], (unsigned)took[1],
               (unsigned)rows.sent, (unsigned)rows.drawn);
  }
  pageRoot(HOME);
}

// Draws the screen again in memory and compares it with what the panel really shows.
void uiPanelCheck(Stream& out) {
  uint16_t* wanted = pageSideBuffer();
  if (!wanted || saverRunning() || currentPage() == APPRUN || edgeGlowing())
    return (void)out.println("panel: nothing to compare");
  uint16_t* back = (uint16_t*)ps_malloc(320 * 240 * 2);
  if (!back) return (void)out.println("panel: no memory");
  displayNow();
  displayAside(wanted);
  M5.Display.readRect(0, 0, 320, 240, (lgfx::swap565_t*)back);
  int wrong = 0, first = -1, last = -1;
  for (int i = 0; i < 320 * 240; i++)
    if (back[i] != wanted[i]) wrong++, last = i / 320, first = first < 0 ? last : first;
  out.printf("panel: %d pixels differ, rows %d to %d\n", wrong, first, last);
  free(back);
}

// Writes random blocks at a bus speed and reads them back from the panel's own memory.
void uiBusTest(Stream& out, uint32_t mhz) {
  auto bus = static_cast<lgfx::Bus_SPI*>(static_cast<lgfx::Panel_Device*>(M5.Display.getPanel())->getBus());
  const int w = 320, h = 40, n = w * h;
  uint16_t* sent = (uint16_t*)heap_caps_malloc(n * 2, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
  uint16_t* back = (uint16_t*)ps_malloc(n * 2);
  if (sent && back) {
    auto c = bus->config();
    uint32_t before = c.freq_write;
    c.freq_write = mhz * 1000000;
    bus->config(c);
    uint32_t wrong = 0;
    for (int i = 0; i < 30; i++) {
      esp_fill_random(sent, n * 2);
      int y = (i % 6) * 40;
      M5.Display.startWrite();
      M5.Display.pushImageDMA(0, y, w, h, (const lgfx::swap565_t*)sent);
      M5.Display.waitDMA();
      M5.Display.endWrite();
      M5.Display.readRect(0, y, w, h, (lgfx::swap565_t*)back);
      for (int k = 0; k < n; k++) wrong += sent[k] != back[k];
    }
    c.freq_write = before;
    bus->config(c);
    displayForget();
    out.printf("bustest: %u MHz, %u of %u pixels wrong\n", mhz, wrong, n * 30);
    lv_obj_invalidate(lv_screen_active());
  }
  free(sent);
  free(back);
}

// ---- layout check ----
// Walks what is on the screen and names text that does not fit, or lies on other text or a key.
// Sent "audit" over serial; scrolled-away content is left out.
struct Placed {
  lv_obj_t* object;
  lv_area_t at;
  bool text;
};

static bool overlap(lv_area_t* both, const lv_area_t* a, const lv_area_t* b) {
  *both = {max(a->x1, b->x1), max(a->y1, b->y1), min(a->x2, b->x2), min(a->y2, b->y2)};
  return both->x1 <= both->x2 && both->y1 <= both->y2;
}

static bool within(const lv_obj_t* child, const lv_obj_t* parent) {
  for (; child; child = lv_obj_get_parent(child))
    if (child == parent) return true;
  return false;
}

static void gatherLabel(lv_obj_t* o, const lv_area_t& a, const lv_area_t& clip, const lv_area_t& seen, std::vector<Placed>& found,
                        Stream& out, int& problems) {
  const char* text = lv_label_get_text(o);
  lv_label_long_mode_t mode = lv_label_get_long_mode(o);
  if (!*text) return;
  const lv_font_t* font = lv_obj_get_style_text_font(o, LV_PART_MAIN);
  int wide = lv_area_get_width(&a), needs = textWidth(text, font);
  bool scrolls = mode == LV_LABEL_LONG_MODE_SCROLL || mode == LV_LABEL_LONG_MODE_SCROLL_CIRCULAR;
  bool oneLine = lv_area_get_height(&a) < 2 * lv_font_get_line_height(font);
  size_t length = strlen(text);
  bool dotted = length > 3 && !strcmp(text + length - 3, "...");  // LVGL has already cut it
  if (mode == LV_LABEL_LONG_MODE_DOTS && oneLine && (needs > wide + 1 || dotted)) {
    out.printf("audit short %d,%d %d<%d \"%s\"\n", (int)a.x1, (int)a.y1, wide, needs, text);
    problems++;
  }
  lv_area_t parent;
  lv_obj_get_coords(lv_obj_get_parent(o), &parent);
  if (!scrolls && (a.x1 < parent.x1 || a.x2 > parent.x2 + 1 || a.x1 < clip.x1 || a.x2 > clip.x2 + 1)) {
    out.printf("audit cut %d..%d in %d..%d \"%s\"\n", (int)a.x1, (int)a.x2, (int)parent.x1, (int)parent.x2, text);
    problems++;
  }
  lv_obj_t* bubble = lv_obj_get_parent(o);
  int around = lv_area_get_width(&parent);
  if (oneLine && around < 220 && lv_obj_is_clickable(bubble) && lv_obj_get_style_radius(bubble, LV_PART_MAIN) > 0 &&
      lv_obj_get_style_bg_opa(bubble, LV_PART_MAIN) > 0 && lv_obj_get_child_count(bubble) == 1 && needs > around - 10) {
    out.printf("audit tight %d in %d \"%s\"\n", needs, around, text);
    problems++;
  }
  // What the letters themselves cover, which can be much less than the box.
  lv_area_t ink = seen;
  if (needs < wide) {
    lv_text_align_t align = lv_obj_get_style_text_align(o, LV_PART_MAIN);
    int left = a.x1 + (align == LV_TEXT_ALIGN_CENTER ? (wide - needs) / 2
                       : align == LV_TEXT_ALIGN_RIGHT ? wide - needs : 0);
    ink.x1 = max<int>(seen.x1, left), ink.x2 = min<int>(seen.x2, left + needs - 1);
  }
  ink.y1 += 2, ink.y2 -= 2;  // the line box is taller than the letters
  if (ink.x2 > ink.x1 && ink.y2 > ink.y1) found.push_back({o, ink, true});
}

static void gatherKey(lv_obj_t* o, const lv_area_t& a, const lv_area_t& clip, const lv_area_t& seen, std::vector<Placed>& found,
                      Stream& out, int& problems) {
  // A key that sticks out sideways is one you can see part of and can hardly press.
  lv_area_t parent = clip;
  if (lv_obj_get_parent(o)) lv_obj_get_coords(lv_obj_get_parent(o), &parent);
  if (a.x1 < max<int>(0, parent.x1) || a.x2 > min<int>(319, parent.x2)) {
    out.printf("audit off %d..%d in %d..%d\n", (int)a.x1, (int)a.x2, (int)parent.x1, (int)parent.x2);
    problems++;
  }
  found.push_back({o, seen, false});
  // A visible key keeps the grid's distance from the edges, unless it scrolls or fills the screen.
  bool scrolls = false;
  for (lv_obj_t* up = lv_obj_get_parent(o); up; up = lv_obj_get_parent(up))
    scrolls |= lv_obj_is_scrollable(up);
  if (!scrolls && lv_area_get_height(&a) < 160 && !lv_color_eq(lv_obj_get_style_bg_color(o, LV_PART_MAIN), hex(pal->bg)) &&
      (a.y2 >= BOTTOM || a.x1 < MARGIN - 2 || a.x2 > 320 - MARGIN + 1)) {
    out.printf("audit edge %d,%d..%d,%d\n", (int)a.x1, (int)a.y1, (int)a.x2, (int)a.y2);
    problems++;
  }
}

static void gather(lv_obj_t* o, lv_area_t clip, std::vector<Placed>& found, Stream& out, int& problems) {
  if (lv_obj_is_hidden(o)) return;
  lv_area_t a;
  lv_obj_get_coords(o, &a);
  lv_area_t seen;
  if (!overlap(&seen, &a, &clip)) return;
  if (lv_obj_check_type(o, &lv_label_class)) return gatherLabel(o, a, clip, seen, found, out, problems);
  if (lv_obj_is_clickable(o) && lv_obj_get_style_bg_opa(o, LV_PART_MAIN) > 0) gatherKey(o, a, clip, seen, found, out, problems);
  for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) gather(lv_obj_get_child(o, i), seen, found, out, problems);
}

void uiAudit(Stream& out) {
  uiWake();
  pageSettle();
  int problems = 0;
  lv_area_t whole = {0, 0, 319, 239};
  // What an opaque full-screen layer (such as the pairing sheet) covers is not on screen.
  uint32_t first = 0;
  bool covered = false;
  for (uint32_t i = 0; i < lv_obj_get_child_count(lv_layer_top()); i++) {
    lv_obj_t* layer = lv_obj_get_child(lv_layer_top(), i);
    lv_area_t a;
    lv_obj_get_coords(layer, &a);
    if (!lv_obj_is_hidden(layer) && lv_area_get_width(&a) >= 320 && lv_area_get_height(&a) >= 240 &&
        lv_obj_get_style_bg_opa(layer, LV_PART_MAIN) == LV_OPA_COVER)
      first = i, covered = true;
  }
  for (lv_obj_t* root : {lv_screen_active(), lv_layer_top()}) {
    if (covered && root != lv_layer_top()) continue;
    std::vector<Placed> found;
    lv_obj_update_layout(root);
    if (covered) {
      for (uint32_t i = first; i < lv_obj_get_child_count(root); i++) gather(lv_obj_get_child(root, i), whole, found, out, problems);
    } else {
      gather(root, whole, found, out, problems);
    }
    for (size_t i = 0; i < found.size(); i++) {
      for (size_t j = i + 1; j < found.size(); j++) {
        const Placed &p = found[i], &q = found[j];
        if (!p.text && !q.text) continue;
        if (within(p.object, q.object) || within(q.object, p.object)) continue;
        lv_area_t both;
        if (!overlap(&both, &p.at, &q.at)) continue;
        const Placed &written = p.text ? p : q, &other = p.text ? q : p;
        out.printf("audit over %d,%d %dx%d \"%s\" / \"%s\"\n", (int)both.x1, (int)both.y1,
                   (int)lv_area_get_width(&both), (int)lv_area_get_height(&both), lv_label_get_text(written.object),
                   other.text ? lv_label_get_text(other.object) : "(a key)");
        problems++;
      }
    }
  }
  out.printf("audit done %d page=%d\n", problems, currentPage());
}

// Every word on screen and where it is, so a test can press a key by its name.
static void listTexts(lv_obj_t* o, lv_area_t clip, Stream& out) {
  if (lv_obj_is_hidden(o)) return;
  lv_area_t a, seen;
  lv_obj_get_coords(o, &a);
  if (!overlap(&seen, &a, &clip)) return;
  if (lv_obj_check_type(o, &lv_label_class)) {
    String text = lv_label_get_text(o);
    text.replace('\n', ' ');
    if (text.length())
      out.printf("text %d,%d %s\n", (int)(seen.x1 + seen.x2) / 2, (int)(seen.y1 + seen.y2) / 2, text.c_str());
  }
  for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) listTexts(lv_obj_get_child(o, i), seen, out);
}

void uiTexts(Stream& out) {
  uiWake();
  pageSettle();
  lv_area_t whole = {0, 0, 319, 239};
  for (lv_obj_t* root : {lv_screen_active(), lv_layer_top()}) {
    lv_obj_update_layout(root);
    listTexts(root, whole, out);
  }
  out.println("text end");
}

// An RGB565 copy of the screen.
void uiCapture(uint16_t* copy) {
  if (saverRunning()) {  // it draws on the panel itself, so read the panel back
    M5.Display.readRect(0, 0, 320, 240, (lgfx::rgb565_t*)copy);
    return;
  }
  uiWake();
  screenLight();
  pageSettle();
  displayCopy(copy);
}

// The same over USB, for checking the design without a camera.
void uiScreenshot(Stream& out) {
  uint16_t* copy = (uint16_t*)ps_malloc(320 * 240 * 2);
  if (!copy) return;
  uiCapture(copy);
  out.println("SHOT 153600");
  out.write((const uint8_t*)copy, 320 * 240 * 2);
  out.println();
  free(copy);
}
