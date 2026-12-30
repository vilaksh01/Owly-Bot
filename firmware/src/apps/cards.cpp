// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Cards: QR codes to hold up for someone to scan. Your business card, a website, an address, a note, what your
// agents have used, your owl. Start from a template, then change anything: the layout, the design, the colours,
// the decoration and every word. The code is always kept readable (core/data/cards.h). The numbers on the Tokens and
// Owl cards are the real ones, never made up.
#include <math.h>

#include "apps/apps.h"
#include "services/pet_life.h"
#include "core/text/plain_text.h"
#include "core/data/cards.h"
#include "core/built_from.h"
#include "core/music/music_log.h"
#include "core/text/text_fit.h"
#include "core/settings.h"
#include "hal/saving.h"
#include "core/state.h"
#include "services/friends.h"
#include "services/owl.h"
#include "ui/fonts.h"
#include "ui/ui_kit.h"

LV_FONT_DECLARE(owly_digits_40)

namespace {

enum class View { List, Templates, Group, Preview, Show, Edit, Looks };
View view = View::List;
int current = 0;           // the card being shown or edited
int typing = -1;           // the field being typed
int group = 0;             // the occasion being looked through
int choices[64], choiceCount = 0, flipAt = 0;  // the templates being flipped through, and the one on show
Card previewCard;          // that template, as it would look: not a card yet
bool previewIsSample = false;  // its words are an example, not yours
int32_t tokensShown = -2;  // what the Tokens card last drew
String query;              // what the template list is filtered by
lv_obj_t* owlStage = nullptr;  // the owl on the card on show, redrawn on its own

const int SHEET_X = 8, SHEET_Y = 32, SHEET_W = 304, SHEET_H = 200;  // the card itself, on the screen
const int TEXT_END = 184;                                           // words stop here: the Edit key is below

CardLive liveNow() {
  static String pet;
  CardLive live;
  pet = petName();
  live.pet = pet.c_str();
  live.level = petLevel();
  for (const Usage& u : st.usage)
    if (u.used && u.tokens >= 0) live.tokens = (live.tokens < 0 ? 0 : live.tokens) + u.tokens;
  static String rows[5];
  TrackStat top[5];
  live.trackCount = musicLog().top(top, 5);
  for (int i = 0; i < live.trackCount; i++) {
    rows[i] = top[i].title;
    if (top[i].artist[0]) rows[i] += String(" - ") + top[i].artist;
    live.tracks[i] = rows[i].c_str();
  }
  return live;
}

Icon iconOf(CardKind kind) {  // each kind has its own owl stamp
  switch (kind) {
    case CardKind::Contact: return Icon::StampTie;
    case CardKind::Link: return Icon::StampGlobe;
    case CardKind::Email: return Icon::StampMail;
    case CardKind::Text: return Icon::StampNote;
    case CardKind::Tokens: return Icon::StampCoin;
    case CardKind::Music: return Icon::StampMusic;
    default: return Icon::Qr;  // the owl itself
  }
}

// The size of the words is the card's choice: a child or a grandparent may want them larger.
const lv_font_t* nameFont(const Card& c) { return c.size == 1 ? &owlyFont20 : c.size == 2 ? &owlyFont14 : &owlyFont16; }
const lv_font_t* textFont(const Card& c) { return c.size == 1 ? &owlyFont14 : &owlyFont12; }

String shownName(const Card& c) { return c.title[0] ? String(c.title) : String(cardKindName(c.kind)); }

// The line under a card's name in the list: what is on it, so the kind is not said twice.
String detailOf(const Card& c, const CardLive& live) {
  switch (c.kind) {
    case CardKind::Contact: return c.name[0] ? String(c.name) : String(c.org);
    case CardKind::Link: return c.url;
    case CardKind::Email: return c.email;
    case CardKind::Text: return c.note;
    case CardKind::Tokens: return live.tokens >= 0 ? String(tokenText(live.tokens).c_str()) : String();
    case CardKind::Music: return live.trackCount ? String(live.tracks[0]) : String();
    default: return live.pet;
  }
}

// A colour part of the way from a to b, for the card's edge: a flat colour, so nothing is blended on the screen.
uint32_t blend(uint32_t a, uint32_t b, int percentOfB) {
  auto channel = [&](int shift) { return ((a >> shift & 255) * (100 - percentOfB) + (b >> shift & 255) * percentOfB) / 100; };
  return channel(16) << 16 | channel(8) << 8 | channel(0);
}

// ---- words that fit. A phone number, an address or a name is put in the largest of the sizes that holds it in
// the lines allowed, broken only where a person would (core/text/text_fit.h), and never scrolled or cut in the middle.
struct Fonts {
  const lv_font_t* list[4];
  int count;
};
Fonts downFrom(const lv_font_t* font) {  // this size, then each smaller one down to 12 px
  const lv_font_t* all[] = {&owlyFont20, &owlyFont16, &owlyFont14, &owlyFont12};
  Fonts out = {{}, 0};
  bool started = false;
  for (const lv_font_t* f : all) {
    started |= f == font;
    if (started) out.list[out.count++] = f;
  }
  if (!out.count) out.list[out.count++] = &owlyFont12;
  return out;
}

// Draws `text` and returns the height it took; 0 when there is no room left above the Edit key.
int put(lv_obj_t* scr, const String& text, const Fonts& fonts, uint32_t colour, int x, int y, int width, int maxLines) {
  if (!text.length()) return 0;
  std::string t = text.c_str();
  for (int k = 0; k < fonts.count; k++) {
    const lv_font_t* font = fonts.list[k];
    int lh = lv_font_get_line_height(font) + 2, room = (TEXT_END - y) / lh;
    int lines = maxLines < room ? maxLines : room;
    if (lines <= 0) return 0;
    Fitted f = fitLines(t, width, lines, [font](const std::string& s) { return textWidth(s.c_str(), font); });
    bool last = k == fonts.count - 1;
    if (f.cut && !last) continue;  // a smaller size would hold it whole
    for (size_t i = 0; i < f.lines.size(); i++) label(scr, String(f.lines[i].c_str()), font, colour, x, y + (int)i * lh, width);
    return (int)f.lines.size() * lh + 2;
  }
  return 0;
}

// The same with one font name, for the screens that have several lines to place.
void line(lv_obj_t* scr, const String& text, const lv_font_t* font, uint32_t colour, int x, int& y, int width, int maxLines = 2) {
  y += put(scr, text, downFrom(font), colour, x, y, width, maxLines);
}

// ---- the list: the same rows as everywhere else, in the theme's colours
void onOpen(lv_event_t* e) {
  current = (int)(intptr_t)lv_event_get_user_data(e);
  view = View::Show;
  rebuildPage();
}
void onHold(lv_event_t* e) {
  current = (int)(intptr_t)lv_event_get_user_data(e);
  view = View::Edit;
  rebuildPage();
}
void onNew(lv_event_t*) {
  query = "";
  view = View::Templates;
  rebuildPage();
}
// A template is looked at before it becomes a card: flip through the ones in its group (or in the search), and
// choose one. Its words are yours if you already have a business card, and an example if you do not.
void showPreview() {
  int index = choices[flipAt];
  previewCard = cardFromTemplate(index);
  previewIsSample = true;
  const Card* mine = nullptr;
  for (int i = 0; i < cardCount() && !mine; i++)
    if (cardAt(i).kind == CardKind::Contact) mine = &cardAt(i);
  switch (previewCard.kind) {
    case CardKind::Contact:
      if (mine) {
        strlcpy(previewCard.name, mine->name, sizeof(previewCard.name)), strlcpy(previewCard.role, mine->role, sizeof(previewCard.role));
        strlcpy(previewCard.org, mine->org, sizeof(previewCard.org)), strlcpy(previewCard.phone, mine->phone, sizeof(previewCard.phone));
        strlcpy(previewCard.email, mine->email, sizeof(previewCard.email)), strlcpy(previewCard.url, mine->url, sizeof(previewCard.url));
        previewIsSample = false;
      } else {
        strlcpy(previewCard.name, "Alex Morgan", sizeof(previewCard.name)), strlcpy(previewCard.role, "Designer", sizeof(previewCard.role));
        strlcpy(previewCard.org, "Studio North", sizeof(previewCard.org)), strlcpy(previewCard.phone, "+1 555 0100", sizeof(previewCard.phone));
        strlcpy(previewCard.email, "alex@example.com", sizeof(previewCard.email)), strlcpy(previewCard.url, "example.com", sizeof(previewCard.url));
      }
      break;
    case CardKind::Link: strlcpy(previewCard.url, "example.com", sizeof(previewCard.url)); break;
    case CardKind::Email: strlcpy(previewCard.email, "alex@example.com", sizeof(previewCard.email)); break;
    case CardKind::Text: strlcpy(previewCard.note, "Hello", sizeof(previewCard.note)); break;
    default: previewIsSample = false; break;  // tokens, owl and top tracks are your own, live
  }
  view = View::Preview;
  rebuildPage();
}

void openPreview(lv_event_t* e) {
  int index = (int)(intptr_t)lv_event_get_user_data(e);
  choiceCount = 0;
  for (int i = 0; i < cardTemplates() && choiceCount < 64; i++) {
    bool same = query.length() ? cardTemplateMatches(i, query.c_str()) : cardTemplate(i).group == cardTemplate(index).group;
    if (!same) continue;
    if (i == index) flipAt = choiceCount;
    choices[choiceCount++] = i;
  }
  showPreview();
}

bool swipe(int direction) {  // sideways in a preview: the next template, or the one before
  if (view != View::Preview || choiceCount < 2) return false;
  flipAt = (flipAt + direction + choiceCount) % choiceCount;
  showPreview();
  return true;
}

void onUse(lv_event_t*) {
  Card made = previewIsSample ? cardFromTemplate(choices[flipAt]) : previewCard;
  if (!cardSet(cardCount(), made)) return (void)toast("Cards", "Eight is the most", SIGNAL);
  current = cardCount() - 1;
  view = View::Edit;
  rebuildPage();
}

// Quick card: forgot your card, or no time? Your name, a number and an email, and it is on the screen. If you
// already have a business card, it is simply shown.
Card quick;
void quickDone() {
  if (!cardSet(cardCount(), quick)) return (void)toast("Cards", "Eight is the most", SIGNAL);
  current = cardCount() - 1;
  view = View::Show;
  rebuildPage();
}
void quickEmail(const String& text) {
  strlcpy(quick.email, plain(text, 47).c_str(), sizeof(quick.email));
  quickDone();
}
void quickPhone(const String& text) {
  strlcpy(quick.phone, plain(text, 23).c_str(), sizeof(quick.phone));
  typeText("Email", "", 47, quickEmail);
}
void quickName(const String& text) {
  if (!plain(text, 31).length()) return;  // no name, no card
  quick = cardFromTemplate(0);
  strlcpy(quick.name, plain(text, 31).c_str(), sizeof(quick.name));
  typeText("Phone", "", 23, quickPhone);
}
void onQuick(lv_event_t*) {
  for (int i = 0; i < cardCount(); i++)
    if (cardAt(i).kind == CardKind::Contact) {
      current = i;
      view = View::Show;
      return rebuildPage();
    }
  typeText("Name", "", 31, quickName);
}

void buildList(lv_obj_t* scr) {
  pressable(button(scr, LV_SYMBOL_PLUS "  New", 184, 30, 128, 34, pal->card, pal->text), onNew);
  pressable(button(scr, "Quick card", 8, 30, 168, 34, pal->accent, PAPER), onQuick);
  if (!cardCount()) {
    iconTile(scr, 128, 80, 64, pal->raised, Icon::Qr);
    lv_obj_align(label(scr, "No cards yet", &owlyFont20, pal->text, 0, 0), LV_ALIGN_TOP_MID, 0, 152);
    lv_obj_align(label(scr, "Make one to share", &owlyFont12, pal->dim, 0, 0), LV_ALIGN_TOP_MID, 0, 182);
    return;
  }
  lv_obj_t* list = makeList(scr, 72, 160);
  CardLive live = liveNow();
  for (int i = 0; i < cardCount(); i++) {
    const Card& c = cardAt(i);
    String detail = detailOf(c, live);
    if (!detail.length() && c.title[0]) detail = cardKindName(c.kind);
    lv_obj_t* r = navRow(list, iconOf(c.kind), SIGNAL, shownName(c), detail, onOpen, i);
    holdable(r, onHold, i);  // edit without opening
  }
}

// ---- new card: templates, listed by the occasion they are for, with a search
void onSearch(const String& text) {
  query = plain(text, 20);
  view = View::Templates;
  rebuildPage();
}
void onSearchTap(lv_event_t*) { typeText("Search", query, 20, onSearch); }
void onGroup(lv_event_t* e) {
  group = (int)(intptr_t)lv_event_get_user_data(e);
  view = View::Group;
  rebuildPage();
}

lv_obj_t* searchField(lv_obj_t* scr) {
  lv_obj_t* field = box(scr, 8, 30, 304, 34, pal->card, 17);
  label(field, query.length() ? query : String("Search"), &owlyFont14, query.length() ? pal->text : pal->dim, 16, 9, 240);
  label(field, LV_SYMBOL_EDIT, &owlyFont14, pal->dim, 270, 9);
  pressable(field, onSearchTap);
  return field;
}

String templateName(const CardTemplate& t) { return T(cardDesignName(t.kind, t.design)) + " - " + T(cardLookName(t.look)); }
String templateNote(const CardTemplate& t) { return T(cardToneName(t.look)) + (t.size == 1 ? String(", ") + T(cardSizeName(1)) : String()); }

// Eight occasions first, then the few templates under one of them: a short list is quick to draw and quick to scan.
// A search skips that and lists what matches, up to a screenful.
void buildTemplates(lv_obj_t* scr) {
  searchField(scr);
  lv_obj_t* list = makeList(scr, 70, 162);
  if (query.length()) {
    int shown = 0;
    for (int i = 0; i < cardTemplates() && shown < 12; i++) {
      const CardTemplate& t = cardTemplate(i);
      if (!cardTemplateMatches(i, query.c_str())) continue;
      navRow(list, iconOf(t.kind), SIGNAL, templateName(t), T(cardGroupName(t.group)), openPreview, i);
      shown++;
    }
    if (!shown) lv_obj_align(label(list, "Nothing found", &owlyFont14, pal->dim, 0, 0), LV_ALIGN_TOP_MID, 0, 20);
    return;
  }
  for (int g = 0; g < GROUPS; g++) {
    int count = 0, first = -1;
    for (int i = 0; i < cardTemplates(); i++)
      if (cardTemplate(i).group == g) count++, first = first < 0 ? i : first;
    if (first >= 0) navRow(list, iconOf(cardTemplate(first).kind), SIGNAL, T(cardGroupName(g)), String(count), onGroup, g);
  }
}

void buildGroup(lv_obj_t* scr) {
  label(scr, cardGroupName(group), &owlyFont20, pal->text, 14, 34, 280);
  lv_obj_t* list = makeList(scr, 66, 166);
  for (int i = 0; i < cardTemplates(); i++) {
    const CardTemplate& t = cardTemplate(i);
    if (t.group == group) navRow(list, iconOf(t.kind), SIGNAL, templateName(t), templateNote(t), openPreview, i);
  }
}

// ---- showing one
void onEdit(lv_event_t*) {
  view = View::Edit;
  rebuildPage();
}

// The card's paper and what is drawn on it. Flat shapes only: no blending, no clipping, a handful of objects, so
// the screen draws it in one pass.
void sheetFor(lv_obj_t* scr, const Card& c) {
  const CardPalette& p = cardPalette(c.look);
  lv_obj_t* sheet = box(scr, SHEET_X, SHEET_Y, SHEET_W, SHEET_H, p.bg, 16);
  lv_obj_set_style_border_width(sheet, 1, 0);  // a pale card on a pale screen still has an edge
  lv_obj_set_style_border_color(sheet, hex(blend(p.bg, p.dim, 40)), 0);
  if (c.deco == 1) box(scr, SHEET_X + 14, SHEET_Y + 10, SHEET_W - 28, 6, p.accent, 3);
  if (c.deco == 2) box(scr, c.layout == 2 ? SHEET_X + SHEET_W - 15 : SHEET_X + 10, SHEET_Y + 18, 5, SHEET_H - 36, p.accent, 2);
  if (c.deco == 3)
    for (int i = 0; i < 3; i++) box(scr, SHEET_X + 16 + i * 12, SHEET_Y + 9, 7, 7, p.accent, 4);
}

// The code on its plate, as large as the room allows in whole pixels; returns the plate's size.
// `align`: 0 the plate starts at x, 1 it ends at x, 2 it is centred on the screen.
int plateWith(lv_obj_t* scr, const Card& c, const std::string& payload, int x, int y, int room, int align) {
  const CardPalette& p = cardPalette(c.look);
  int modules = cardFits(payload) ? qrModules((int)payload.size()) : 0;
  int scale = modules ? qrScale((int)payload.size(), room) : 0;
  int size = modules && scale ? modules * scale : 120;
  int plateSize = size + 16;
  if (align == 1) x -= plateSize;
  if (align == 2) x = (320 - plateSize) / 2;
  lv_obj_t* plate = box(scr, x, y, plateSize, plateSize, p.qrPlate, 14);
  if (!modules || !scale) {
    lv_obj_t* why = label(plate, payload.empty() ? "Nothing to show yet" : "Too long for a code", &owlyFont14, p.qrInk, 0, 0, plateSize - 20);
    lv_label_set_long_mode(why, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_height(why, LV_SIZE_CONTENT);
    lv_obj_set_style_text_align(why, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(why);
    return plateSize;
  }
  lv_obj_t* code = lv_qrcode_create(plate);
  lv_qrcode_set_size(code, size);
  lv_qrcode_set_dark_color(code, hex(p.qrInk));
  lv_qrcode_set_light_color(code, hex(p.qrPlate));
  lv_qrcode_update(code, payload.c_str(), payload.length());
  lv_obj_center(code);
  return plateSize;
}

// The numbers, for the Tokens card: real totals and the percent each agent has used, or nothing.
void tokensBody(lv_obj_t* scr, const Card& c, const CardLive& live, int x, int y, int width) {
  const CardPalette& p = cardPalette(c.look);
  String who = c.name[0] ? String(c.name) : shownName(c);
  if (c.design == 2) {  // badge: one tight block
    line(scr, who, nameFont(c), p.text, x, y, width);
    line(scr, live.tokens >= 0 ? String(tokenText(live.tokens).c_str()) + " " + T("Tokens") : String("No usage yet"), &owlyFont16, p.accent, x, y, width);
    line(scr, "in 5 h", &owlyFont12, p.dim, x, y, width, 1);
    return;
  }
  if (c.design == 1) {  // meter: how much of each limit is used
    line(scr, who, &owlyFont14, p.text, x, y, width, 1);
    bool any = false;
    for (const Usage& u : st.usage) {
      if (!u.used || (u.h5 < 0 && u.d7 < 0) || y + 30 > TEXT_END) continue;
      any = true;
      line(scr, u.agent, &owlyFont12, p.dim, x, y, width, 1);
      const struct {
        const char* name;
        int percent;
      } bars[] = {{"5 h", u.h5}, {"7 d", u.d7}};
      for (const auto& b : bars) {
        if (b.percent < 0 || y + 14 > TEXT_END) continue;
        label(scr, b.name, &owlyFont12, p.dim, x, y - 1);
        box(scr, x + 26, y + 4, width - 26, 6, blend(p.bg, p.dim, 45), 3);
        box(scr, x + 26, y + 4, max(6, (width - 26) * min(b.percent, 100) / 100), 6, p.accent, 3);
        y += 16;
      }
    }
    if (!any) line(scr, live.tokens >= 0 ? String(tokenText(live.tokens).c_str()) + " " + T("tokens in 5 h") : String("No usage yet"), &owlyFont12, p.dim, x, y, width);
    return;
  }
  line(scr, who, textFont(c), p.text, x, y, width, 1);  // counter: the number, big
  if (live.tokens < 0) return line(scr, "No usage yet", &owlyFont16, p.dim, x, y, width);
  std::string text = tokenText(live.tokens);
  size_t cut = text.find_first_not_of("0123456789.");
  lv_obj_t* row = box(scr, x, y, width, 48, p.bg, 0);
  lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
  lv_obj_set_style_pad_all(row, 0, 0);
  lv_obj_set_style_pad_column(row, 4, 0);
  lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
  label(row, text.substr(0, cut).c_str(), &owly_digits_40, p.text, 0, 0);
  if (cut != std::string::npos) label(row, text.substr(cut).c_str(), &owlyFont20, p.dim, 0, 0);
  y += 52;
  line(scr, "tokens in 5 h", &owlyFont12, p.dim, x, y, width, 1);
}

void drawOwlOnCard(lv_event_t* e) {
  lv_area_t a;
  lv_obj_t* stage = lv_event_get_target_obj(e);
  lv_obj_get_coords(stage, &a);
  float k = (intptr_t)lv_obj_get_user_data(stage) ? 1.0f : 0.7f;
  drawOwl(lv_event_get_layer(e), (a.x1 + a.x2) / 2.0f, (a.y1 + a.y2) / 2.0f, k, idlePose());
}

void owlBody(lv_obj_t* scr, const Card& c, const CardLive& live, int x, int y, int width) {
  const CardPalette& p = cardPalette(c.look);
  String name = live.pet;
  if (c.design == 1) {  // stats
    line(scr, name, nameFont(c), p.accent, x, y, width, 1);
    line(scr, T("Level") + " " + String(live.level), &owlyFont14, p.text, x, y, width, 1);
    if (owlDays() > 1) line(scr, T("Day") + " " + String(owlDays()), &owlyFont14, p.text, x, y, width, 1);
    line(scr, T("Met") + " " + String(friendsMet()), &owlyFont14, p.text, x, y, width, 1);
    return;
  }
  int height = c.design == 0 ? 92 : 60;
  lv_obj_t* stage = box(scr, x, y, width, height, p.bg, 16);
  lv_obj_set_style_bg_opa(stage, LV_OPA_TRANSP, 0);
  lv_obj_set_user_data(stage, (void*)(intptr_t)(c.design == 0));
  lv_obj_add_event_cb(stage, drawOwlOnCard, LV_EVENT_DRAW_MAIN_END, nullptr);
  owlStage = stage;
  y += height + 4;
  line(scr, name, c.design == 2 ? &owlyFont20 : nameFont(c), p.accent, x, y, width, 1);
  if (c.design == 0) line(scr, T("Level") + " " + String(live.level), &owlyFont12, p.dim, x, y, width, 1);
}

String minutes(uint32_t seconds) { return String((seconds + 30) / 60) + " min"; }

// What you listen to most: real seconds, counted while it played. Nothing is shown that was not heard.
void musicBody(lv_obj_t* scr, const Card& c, int x, int y, int width) {
  const CardPalette& p = cardPalette(c.look);
  TrackStat top[3];
  int n = musicLog().top(top, 3);
  String who = c.name[0] ? String(c.name) : shownName(c);
  if (!n) {
    line(scr, who, nameFont(c), p.text, x, y, width, 1);
    line(scr, "Nothing played yet", textFont(c), p.dim, x, y, width);
    line(scr, "Play music with Owly connected", textFont(c), p.dim, x, y, width, 3);
    return;
  }
  if (c.design == 1) {  // number one, big
    line(scr, "Most played", textFont(c), p.dim, x, y, width, 1);
    line(scr, top[0].title, &owlyFont20, p.text, x, y, width);
    line(scr, top[0].artist, nameFont(c), p.accent, x, y, width, 1);
    line(scr, String(top[0].plays) + "x  -  " + minutes(top[0].seconds), textFont(c), p.dim, x, y, width, 1);
    return;
  }
  if (c.design == 2) {  // artists
    ArtistStat artists[3];
    int m = musicLog().artists(artists, 3);
    line(scr, who, textFont(c), p.dim, x, y, width, 1);
    for (int i = 0; i < m; i++) {
      line(scr, artists[i].name, nameFont(c), i ? p.text : p.accent, x, y, width, 1);
      line(scr, minutes(artists[i].seconds), textFont(c), p.dim, x, y, width, 1);
    }
    return;
  }
  line(scr, who, textFont(c), p.dim, x, y, width, 1);  // top three
  for (int i = 0; i < n; i++) {
    line(scr, String(i + 1) + "  " + top[i].title, &owlyFont14, i ? p.text : p.accent, x, y, width, 1);
    line(scr, top[i].artist, &owlyFont12, p.dim, x, y, width, 1);
  }
}

// The name written down the card, one letter under another, as on a Japanese or Chinese card. (A character
// the screen's fonts do not have shows as a box; the code still carries it.)
void verticalName(lv_obj_t* scr, const char* name, const lv_font_t* font, uint32_t colour, int x, int y) {
  int lh = lv_font_get_line_height(font);
  for (const char* at = name; *at && y + lh <= TEXT_END;) {
    unsigned char lead = (unsigned char)*at;
    int length = lead >= 0xF0 ? 4 : lead >= 0xE0 ? 3 : lead >= 0xC0 ? 2 : 1;
    String one;
    one.concat(at, length);
    at += length;
    if (one == " ") {
      y += lh / 2;
      continue;
    }
    label(scr, one, font, colour, x, y);
    y += lh;
  }
}

void contactBody(lv_obj_t* scr, const Card& c, int x, int y, int width) {
  const CardPalette& p = cardPalette(c.look);
  const lv_font_t *big = nameFont(c), *small = textFont(c);
  if (c.design == 2) {
    line(scr, c.name, &owlyFont20, p.text, x, y, width, 3);
    return;
  }
  if (c.design == 3) {  // vertical: the name down the card, the rest beside it
    verticalName(scr, c.name, &owlyFont20, p.text, x, y);
    int beside = x + 34, rest = width - 34, top = y;
    line(scr, c.role, small, p.dim, beside, top, rest);
    line(scr, c.org, small, p.dim, beside, top, rest);
    return;
  }
  if (c.design == 4) {  // a name tag: "HELLO, my name is"
    lv_obj_t* tag = box(scr, x, y, width, 28, p.accent, 8);
    lv_obj_center(label(tag, "HELLO", &owlyFont16, p.bg, 0, 0));
    y += 32;
    line(scr, "my name is", small, p.dim, x, y, width, 1);
    line(scr, c.name, big, p.text, x, y, width, 2);
    line(scr, c.role, small, p.dim, x, y, width);
    return;
  }
  line(scr, c.name, big, p.text, x, y, width, 2);
  if (c.design == 1) {  // details: how to reach you
    line(scr, c.phone, small, p.text, x, y, width);
    line(scr, c.email, small, p.text, x, y, width);
    line(scr, c.url, small, p.text, x, y, width);
    return;
  }
  line(scr, c.role, small, p.dim, x, y, width);
  line(scr, c.org, small, p.dim, x, y, width);
}

// One card on its paper: yours, or a template being looked at (`preview`), where the button says Use this.
void drawCard(lv_obj_t* scr, const Card& c, bool preview) {
  const CardPalette& p = cardPalette(c.look);
  CardLive live = liveNow();
  std::string payload = cardPayload(c, live);
  stayAwake();  // somebody is reading the screen with their phone
  tokensShown = live.tokens;
  owlStage = nullptr;
  sheetFor(scr, c);
  if (c.layout == 1) {  // the code as large as the screen allows
    plateWith(scr, c, payload, 0, SHEET_Y + 6, 172, 2);
    pressable(button(scr, preview ? "Use this" : "Edit", SHEET_X + 8, SHEET_Y + SHEET_H - 42, preview ? 84 : 52, 34, preview ? p.accent : p.text, p.bg), preview ? onUse : onEdit);
    return;
  }
  bool codeFirst = c.layout == 2;  // the words on the right: some people read a card from that side
  int plateY = SHEET_Y + (SHEET_H - 188) / 2;
  int plate = plateWith(scr, c, payload, codeFirst ? SHEET_X + 8 : SHEET_X + SHEET_W - 8, plateY, 172, codeFirst ? 0 : 1);
  bool band = c.deco == 1 || c.deco == 3, stripe = c.deco == 2;
  int y = SHEET_Y + (band ? 26 : 16);
  int x = codeFirst ? SHEET_X + 8 + plate + 12 : SHEET_X + (stripe ? 26 : 16);
  int right = codeFirst ? SHEET_X + SHEET_W - (stripe ? 24 : 14) : SHEET_X + SHEET_W - 8 - plate - 8;
  int width = right - x;
  if (width < 72) width = 72;
  if (c.kind == CardKind::Tokens) tokensBody(scr, c, live, x, y, width);
  else if (c.kind == CardKind::Owl) owlBody(scr, c, live, x, y, width);
  else if (c.kind == CardKind::Music) musicBody(scr, c, x, y, width);
  else if (c.kind == CardKind::Contact) contactBody(scr, c, x, y, width);
  else {
    line(scr, shownName(c), nameFont(c), p.text, x, y, width, 2);
    line(scr, c.kind == CardKind::Link ? c.url : c.kind == CardKind::Email ? c.email : c.note, textFont(c), p.dim, x, y, width, 4);
  }
  pressable(button(scr, preview ? "Use this" : "Edit", x, SHEET_Y + SHEET_H - 42, min(84, width), 34, preview ? p.accent : p.text, p.bg),
            preview ? onUse : onEdit);
  if (preview && choiceCount > 1)  // where in the group: swipe sideways for the next
    label(scr, String(flipAt + 1) + " / " + String(choiceCount), &owlyFont12, p.dim, x, SHEET_Y + SHEET_H - 60, width);
}

void buildShow(lv_obj_t* scr) { drawCard(scr, cardAt(current), false); }
void buildPreview(lv_obj_t* scr) { drawCard(scr, previewCard, true); }

// ---- editing
struct Field {
  const char* label;
  char* (*where)(Card&);
  int limit;
  bool wanted[(int)CardKind::COUNT];
};
const Field FIELDS[] = {
    {"Title", [](Card& c) { return c.title; }, 19, {1, 1, 1, 1, 1, 1, 1}},
    {"Name", [](Card& c) { return c.name; }, 31, {1, 0, 0, 0, 1, 0, 1}},
    {"Role", [](Card& c) { return c.role; }, 31, {1, 0, 0, 0, 0, 0, 0}},
    {"Company", [](Card& c) { return c.org; }, 31, {1, 0, 0, 0, 0, 0, 0}},
    {"Phone", [](Card& c) { return c.phone; }, 23, {1, 0, 0, 0, 0, 0, 0}},
    {"Email", [](Card& c) { return c.email; }, 47, {1, 0, 1, 0, 0, 0, 0}},
    {"Website", [](Card& c) { return c.url; }, 71, {1, 1, 0, 0, 1, 1, 1}},
    {"Note", [](Card& c) { return c.note; }, 119, {1, 0, 0, 1, 0, 0, 0}},
};

void saveField(const String& text) {
  Card c = cardAt(current);
  strlcpy(FIELDS[typing].where(c), plain(text, FIELDS[typing].limit).c_str(), FIELDS[typing].limit + 1);
  cardSet(current, c);
  rebuildPage(pageScroll());
}
void onField(lv_event_t* e) {
  typing = (int)(intptr_t)lv_event_get_user_data(e);
  Card c = cardAt(current);
  typeText(FIELDS[typing].label, FIELDS[typing].where(c), FIELDS[typing].limit, saveField);
}

enum { KIND, LAYOUT, DESIGN, LOOK, DECO, SIZE, ORDER };
void onStyle(lv_event_t* e) {
  Card c = cardAt(current);
  switch ((int)(intptr_t)lv_event_get_user_data(e)) {
    case KIND:
      c.kind = (CardKind)(((int)c.kind + 1) % (int)CardKind::COUNT);
      c.design = 0;
      break;
    case LAYOUT: c.layout = (c.layout + 1) % LAYOUTS; break;
    case SIZE: c.size = (c.size + 1) % SIZES; break;
    case ORDER: c.order = !c.order; break;
    case DESIGN: c.design = (c.design + 1) % cardDesigns(c.kind); break;
    case LOOK:
      view = View::Looks;
      return rebuildPage();
    default: c.deco = (c.deco + 1) % DECOS; break;
  }
  cardSet(current, c);
  rebuildPage(pageScroll());
}
void onShow(lv_event_t*) {
  view = View::Show;
  rebuildPage();
}
void onDelete(lv_event_t*) {
  cardRemove(current);
  view = View::List;
  rebuildPage();
}

lv_obj_t* row(lv_obj_t* list, const String& key, const String& value, lv_event_cb_t cb, intptr_t data) {
  lv_obj_t* r = card(list, 44);
  label(r, key, &owlyFont12, pal->dim, 14, 15, 90);
  label(r, value.length() ? value : String("-"), &owlyFont14, value.length() ? pal->text : pal->dim, 106, 13, 176);
  pressable(r, cb, data);
  return r;
}

void buildEdit(lv_obj_t* scr) {
  const Card& c = cardAt(current);
  lv_obj_t* list = makeList(scr, 32, 136);
  row(list, "Type", cardKindName(c.kind), onStyle, KIND);
  row(list, "Layout", cardLayoutName(c.layout), onStyle, LAYOUT);
  if (cardDesigns(c.kind) > 1) row(list, "Design", cardDesignName(c.kind, c.design), onStyle, DESIGN);
  row(list, "Size", cardSizeName(c.size), onStyle, SIZE);
  row(list, "Colour", T(cardLookName(c.look)) + ", " + T(cardToneName(c.look)), onStyle, LOOK);
  row(list, "Decor", cardDecoName(c.deco), onStyle, DECO);
  if (c.kind == CardKind::Contact) row(list, "Name order", c.order ? "Family first" : "Given first", onStyle, ORDER);
  Card copy = c;
  for (int i = 0; i < (int)(sizeof(FIELDS) / sizeof(*FIELDS)); i++)
    if (FIELDS[i].wanted[(int)c.kind]) row(list, FIELDS[i].label, FIELDS[i].where(copy), onField, i);
  std::string payload = cardPayload(c, liveNow());
  char room[24];
  snprintf(room, sizeof(room), "%d / %d", (int)payload.size(), CODE_MAX);
  label(scr, room, &owlyFont12, (int)payload.size() > CODE_MAX ? pal->accent : pal->dim, 14, 172);
  pressable(button(scr, "Show", 8, BOTTOM - 40, 148, 40, pal->accent, PAPER), onShow);
  confirmButton(scr, "Delete", "Tap again", 164, BOTTOM - 40, 148, 40, onDelete);
}

// ---- colour: nine hues and a light or a dark tone, and what that looks like
void onHue(lv_event_t* e) {
  Card c = cardAt(current);
  c.look = (uint8_t)((intptr_t)lv_event_get_user_data(e) * 2 + c.look % 2);
  cardSet(current, c);
  rebuildPage();
}
void onTone(lv_event_t* e) {
  Card c = cardAt(current);
  c.look = (uint8_t)(c.look / 2 * 2 + (intptr_t)lv_event_get_user_data(e));
  cardSet(current, c);
  rebuildPage();
}

void buildLooks(lv_obj_t* scr) {
  const Card& c = cardAt(current);
  for (int h = 0; h < HUES; h++) {
    const CardPalette& p = cardPalette(h * 2 + c.look % 2);
    lv_obj_t* dot = box(scr, 10 + h * 34, 40, 28, 28, p.accent, 14);
    bool chosen = h == c.look / 2;
    lv_obj_set_style_border_width(dot, chosen ? 3 : 0, 0);
    lv_obj_set_style_border_color(dot, hex(pal->text), 0);
    lv_obj_set_ext_click_area(dot, 3);
    pressable(dot, onHue, h);
  }
  for (int t = 0; t < 2; t++) {
    bool chosen = t == c.look % 2;
    pressable(button(scr, T(cardToneName(t)), 8 + t * 156, 80, 148, 38, chosen ? pal->accent : pal->card, chosen ? PAPER : pal->text), onTone, t);
  }
  const CardPalette& p = cardPalette(c.look);  // what it will look like
  lv_obj_t* sample = box(scr, 8, 130, 304, 96, p.bg, 16);
  lv_obj_set_style_border_width(sample, 1, 0);
  lv_obj_set_style_border_color(sample, hex(blend(p.bg, p.dim, 40)), 0);
  box(sample, 16, 16, 6, 64, p.accent, 3);
  label(sample, c.name[0] ? String(c.name) : String("Aa Bb Cc"), &owlyFont20, p.text, 34, 14, 180);
  label(sample, c.role[0] ? String(c.role) : String("0123456789"), &owlyFont14, p.dim, 34, 42, 180);
  lv_obj_t* pill = box(sample, 34, 68, 70, 16, p.accent, 8);
  (void)pill;
  lv_obj_t* plate = box(sample, 224, 12, 70, 70, p.qrPlate, 10);
  for (int i = 0; i < 3; i++) box(plate, i == 1 ? 40 : 8, i == 2 ? 40 : 8, 22, 22, p.qrInk, 3);
  box(plate, 40, 40, 22, 22, p.qrInk, 11);
}

// Everything a card can show. A code somebody is scanning is not taken away for news that is not on it.
BuiltFrom made;
BuiltFrom keyOf() {
  BuiltFrom k;
  k.number(cardCount());
  for (int i = 0; i < cardCount(); i++) {
    const Card& c = cardAt(i);
    k.number((int)c.kind).bytes(&c.layout, 6);
    for (const char* words : {c.title, c.name, c.role, c.org, c.phone, c.email, c.url, c.note}) k.text(words);
  }
  CardLive live = liveNow();
  k.text(live.pet).number(live.level).number(live.tokens).number(owlDays()).number(friendsMet());
  for (const Usage& u : st.usage)
    if (u.used) k.text(u.agent.c_str()).number(u.h5).number(u.d7);
  TrackStat top[3];
  for (int i = 0, n = musicLog().top(top, 3); i < n; i++)
    k.text(top[i].title).text(top[i].artist).number(top[i].plays).text(minutes(top[i].seconds).c_str());
  ArtistStat artists[3];
  for (int i = 0, n = musicLog().artists(artists, 3); i < n; i++) k.text(artists[i].name).text(minutes(artists[i].seconds).c_str());
  return k;
}
bool update() { return keyOf() == made; }

void build(lv_obj_t* scr) {
  made = keyOf();
  if ((view == View::Show || view == View::Edit || view == View::Looks) && current >= cardCount()) view = View::List;
  switch (view) {
    case View::List: return buildList(scr);
    case View::Templates: return buildTemplates(scr);
    case View::Group: return buildGroup(scr);
    case View::Preview: return buildPreview(scr);
    case View::Show: return buildShow(scr);
    case View::Looks: return buildLooks(scr);
    default: return buildEdit(scr);
  }
}

bool back() {
  switch (view) {
    case View::List: return false;
    case View::Edit: view = View::Show; break;
    case View::Looks: view = View::Edit; break;
    case View::Group: view = View::Templates; break;
    case View::Preview: view = query.length() ? View::Templates : View::Group; break;
    default: view = View::List; break;
  }
  rebuildPage();
  return true;
}

void enter() {
  view = View::List;
  query = "";
}

void tick(uint32_t now) {  // the Tokens and Owl cards show what is true now
  static uint32_t last = 0;
  if (view != View::Show || current >= cardCount()) return;
  const Card& c = cardAt(current);
  if (c.kind == CardKind::Owl && owlStage) {  // the owl breathes: only its own corner is redrawn
    if (now - last >= (saving() ? 400u : 100u)) last = now, lv_obj_invalidate(owlStage);
  } else if (c.kind == CardKind::Tokens && now - last >= 1000) {
    last = now;
    if (liveNow().tokens != tokensShown) rebuildPage();
  }
}

}  // namespace

const App cardsApp = {"Cards", build, tick, nullptr, back, enter, true, swipe, nullptr, 0, 0, update};
