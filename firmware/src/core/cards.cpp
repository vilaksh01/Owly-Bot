// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/cards.h"

#include "core/colour.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>

const char* const HOME_PAGE = "https://github.com/vilaksh01/Owly-Bot";

std::string vcardText(const char* text) {
  std::string out;
  for (const char* p = text; *p; p++) {
    if (*p == '\\' || *p == ',' || *p == ';') out += '\\', out += *p;
    else if (*p == '\n') out += "\\n";
    else if ((unsigned char)*p >= 32 || (*p & 0x80)) out += *p;
  }
  return out;
}

static std::string trimmed(const char* s) {
  std::string t = s;
  size_t a = t.find_first_not_of(" \t\r\n"), b = t.find_last_not_of(" \t\r\n");
  return a == std::string::npos ? std::string() : t.substr(a, b - a + 1);
}

std::string webAddress(const char* text) {
  std::string t = trimmed(text), out;
  for (char c : t)
    if (c != ' ') out += c;
  if (out.empty()) return out;
  if (out.find("://") != std::string::npos || out.compare(0, 7, "mailto:") == 0 || out.compare(0, 4, "tel:") == 0) return out;
  return "https://" + out;
}

std::string tokenText(int32_t tokens) {
  char text[16];
  if (tokens < 0) return "";
  if (tokens >= 10000000) snprintf(text, sizeof(text), "%dM", (int)(tokens / 1000000));
  else if (tokens >= 1000000) snprintf(text, sizeof(text), "%d.%dM", (int)(tokens / 1000000), (int)(tokens / 100000 % 10));
  else if (tokens >= 1000) snprintf(text, sizeof(text), "%dk", (int)(tokens / 1000));
  else snprintf(text, sizeof(text), "%d", (int)tokens);
  return text;
}

static void line(std::string& out, const char* key, const char* value) {
  std::string v = trimmed(value);
  if (v.empty()) return;
  out += key + vcardText(v.c_str()) + "\n";
}

static std::string vcard(const Card& c) {
  std::string name = trimmed(c.name);
  if (name.empty()) return "";
  // Western names put the family name last; in East Asia it comes first ("Yamada Taro").
  size_t space = c.order ? name.find(' ') : name.rfind(' ');
  std::string first = space == std::string::npos ? "" : name.substr(0, space);
  std::string rest = space == std::string::npos ? name : name.substr(space + 1);
  std::string family = c.order ? (space == std::string::npos ? name : first) : rest;
  std::string given = c.order ? (space == std::string::npos ? "" : rest) : first;
  std::string out = "BEGIN:VCARD\nVERSION:3.0\n";
  out += "N:" + vcardText(family.c_str()) + ";" + vcardText(given.c_str()) + ";;;\n";
  line(out, "FN:", name.c_str());
  line(out, "ORG:", c.org);
  line(out, "TITLE:", c.role);
  line(out, "TEL:", c.phone);
  line(out, "EMAIL:", c.email);
  std::string url = webAddress(c.url);
  line(out, "URL:", url.c_str());
  line(out, "NOTE:", c.note);
  out += "END:VCARD";
  return out;
}

static std::string linkOf(const Card& c) {
  std::string url = webAddress(c.url);
  return url.empty() ? std::string(HOME_PAGE) : url;
}

std::string cardPayload(const Card& c, const CardLive& live) {
  switch (c.kind) {
    case CardKind::Contact: return vcard(c);
    case CardKind::Link: return webAddress(c.url);
    case CardKind::Email: {
      std::string e = trimmed(c.email);
      return e.find('@') == std::string::npos ? std::string() : "mailto:" + e;
    }
    case CardKind::Text: return trimmed(c.note);
    case CardKind::Tokens: {
      std::string out;
      std::string who = trimmed(c.name), n = tokenText(live.tokens);
      if (!n.empty()) out = (who.empty() ? "" : who + ": ") + n + " tokens in 5 h with Owly\n";  // only when it is known
      return out + linkOf(c);
    }
    case CardKind::Music: {
      if (live.trackCount <= 0) return "";  // nothing listened to yet: nothing to claim
      std::string out = "My top tracks\n", tail = "\n" + linkOf(c);
      for (int i = 0; i < live.trackCount && i < 5; i++) {
        std::string row = std::to_string(i + 1) + ". " + live.tracks[i] + "\n";
        if (out.size() + row.size() + tail.size() - 1 > (size_t)CODE_MAX) break;  // the code holds only so much
        out += row;
      }
      out.pop_back();  // the last newline: the link follows on its own line
      return out + tail;
    }
    case CardKind::Owl: {
      std::string pet = trimmed(live.pet);
      if (pet.empty()) return "";
      char level[24];
      snprintf(level, sizeof(level), ", level %d\n", live.level);
      return pet + ", an Owly owl" + level + linkOf(c);
    }
    default: return "";
  }
}

bool cardFits(const std::string& payload) { return !payload.empty() && (int)payload.size() <= CODE_MAX; }

// Byte-mode capacity at level M, QR versions 1 to 15.
static const int CAPACITY[] = {14, 26, 42, 62, 84, 106, 122, 152, 180, 213, 251, 287, 331, 362, 412};

int qrModules(int bytes) {
  for (int v = 1; v <= 15; v++)
    if (bytes <= CAPACITY[v - 1]) return 17 + 4 * v;
  return 0;
}

int qrScale(int bytes, int room, int most) {
  int modules = qrModules(bytes);
  if (!modules) return 0;
  int s = room / modules;
  return s > most ? most : s;
}

static double channel(uint32_t v) {
  double c = v / 255.0;
  return c <= 0.03928 ? c / 12.92 : pow((c + 0.055) / 1.055, 2.4);
}
static double luminance(uint32_t rgb) {
  return 0.2126 * channel(rgb >> 16 & 255) + 0.7152 * channel(rgb >> 8 & 255) + 0.0722 * channel(rgb & 255);
}
double contrastRatio(uint32_t a, uint32_t b) {
  double x = luminance(a), y = luminance(b);
  if (x < y) std::swap(x, y);
  return (x + 0.05) / (y + 0.05);
}

static const char* const HUE_NAMES[HUES] = {"Neutral", "Red", "Orange", "Amber", "Green", "Teal", "Blue", "Violet", "Pink"};
static const float HUE_ANGLE[HUES] = {0, 25, 55, 85, 145, 190, 250, 295, 350};  // degrees on the OKLCH wheel

// Lightness and chroma for each role, one set for a light tone and one for a dark one. Only the hue changes
// between palettes. The accent is a vivid mid tone on light paper and a bright one on dark.
struct Steps {
  float bg, bgC, text, textC, dim, dimC, accent, accentC, ink, inkC, plate, plateC;
};
static const Steps LIGHT = {0.975f, 0.016f, 0.24f, 0.035f, 0.46f, 0.035f, 0.52f, 0.17f, 0.20f, 0.03f, 1.0f, 0.0f};
static const Steps DARK = {0.22f, 0.03f, 0.96f, 0.012f, 0.74f, 0.03f, 0.76f, 0.15f, 0.17f, 0.02f, 0.97f, 0.01f};

static CardPalette make(int look) {
  int hue = look / 2 % HUES;
  const Steps& k = look % 2 ? DARK : LIGHT;
  float h = HUE_ANGLE[hue], tint = hue ? 1.0f : 0.0f;  // neutral has no colour in it
  CardPalette p;
  p.name = HUE_NAMES[hue];
  p.bg = oklchToRgb(k.bg, k.bgC * tint, h), p.text = oklchToRgb(k.text, k.textC * tint, h);
  p.dim = oklchToRgb(k.dim, k.dimC * tint, h), p.qrInk = oklchToRgb(k.ink, k.inkC * tint, h);
  p.qrPlate = oklchToRgb(k.plate, k.plateC * tint, h);
  // Neutral borrows amber on dark and plain ink on light, so that it still has an accent.
  p.accent = hue ? oklchToRgb(k.accent, k.accentC, h) : look % 2 ? oklchToRgb(0.76f, 0.13f, 85) : oklchToRgb(0.25f, 0, 0);
  return p;
}

const CardPalette& cardPalette(int look) {
  static CardPalette made[LOOKS];
  static bool ready = false;
  if (!ready) {
    for (int i = 0; i < LOOKS; i++) made[i] = make(i);
    ready = true;
  }
  return made[look < 0 || look >= LOOKS ? 0 : look];
}
uint32_t qrPlate(int look) { return cardPalette(look).qrPlate; }
uint32_t qrInk(int look) { return cardPalette(look).qrInk; }

// Starting points, grouped by what they make. look = hue * 2 + tone (0 light, 1 dark); the fields are kind, layout
// (0 words left, 1 code only, 2 words right), design, look, decoration, text size, name order. Their names are made
// from the design and the colour, so they need no words of their own.
#define H(n, tone) ((n)*2 + (tone))
enum { WORK, EVENTS, PERSONAL, KIDS, LINKS, TOKENS, OWL, MUSIC };
static const CardTemplate TEMPLATES[] = {
    // work
    {CardKind::Contact, 0, 0, H(0, 0), 0, 0, 0, WORK}, {CardKind::Contact, 0, 1, H(0, 0), 1, 0, 0, WORK},
    {CardKind::Contact, 0, 0, H(6, 0), 1, 0, 0, WORK}, {CardKind::Contact, 0, 1, H(5, 0), 2, 0, 0, WORK},
    {CardKind::Contact, 0, 0, H(4, 0), 2, 0, 0, WORK}, {CardKind::Contact, 0, 1, H(7, 1), 2, 0, 0, WORK},
    {CardKind::Contact, 0, 0, H(6, 1), 1, 0, 0, WORK}, {CardKind::Contact, 1, 2, H(0, 1), 0, 0, 0, WORK},
    // events: trade shows and conferences, read across a table or a crowd
    {CardKind::Contact, 0, 1, H(0, 1), 1, 1, 0, EVENTS}, {CardKind::Contact, 0, 4, H(6, 1), 1, 1, 0, EVENTS},
    {CardKind::Contact, 0, 2, H(0, 1), 1, 1, 0, EVENTS}, {CardKind::Contact, 0, 4, H(3, 0), 3, 1, 0, EVENTS},
    {CardKind::Contact, 0, 2, H(1, 0), 3, 1, 0, EVENTS}, {CardKind::Contact, 0, 1, H(2, 0), 1, 1, 0, EVENTS},
    // personal
    {CardKind::Contact, 0, 0, H(8, 0), 3, 0, 0, PERSONAL}, {CardKind::Contact, 0, 0, H(7, 0), 2, 0, 0, PERSONAL},
    {CardKind::Contact, 2, 3, H(0, 0), 0, 1, 1, PERSONAL}, {CardKind::Contact, 2, 3, H(3, 0), 2, 1, 1, PERSONAL},
    // kids: big and bright
    {CardKind::Contact, 0, 4, H(8, 0), 3, 1, 0, KIDS}, {CardKind::Contact, 0, 4, H(3, 0), 3, 1, 0, KIDS},
    {CardKind::Contact, 0, 2, H(2, 0), 3, 1, 0, KIDS}, {CardKind::Contact, 0, 4, H(4, 0), 2, 1, 0, KIDS},
    // a website, an email, a note
    {CardKind::Link, 0, 0, H(6, 0), 1, 0, 0, LINKS},   {CardKind::Link, 0, 0, H(4, 0), 2, 0, 0, LINKS},
    {CardKind::Link, 0, 0, H(0, 1), 0, 0, 0, LINKS},   {CardKind::Email, 0, 0, H(8, 0), 3, 0, 0, LINKS},
    {CardKind::Email, 0, 0, H(5, 0), 2, 0, 0, LINKS},  {CardKind::Text, 0, 0, H(3, 0), 0, 0, 0, LINKS},
    {CardKind::Text, 0, 0, H(0, 0), 0, 1, 0, LINKS},
    // what your agents have used
    {CardKind::Tokens, 0, 0, H(4, 1), 0, 0, 0, TOKENS}, {CardKind::Tokens, 0, 1, H(0, 1), 1, 0, 0, TOKENS},
    {CardKind::Tokens, 0, 2, H(7, 1), 3, 0, 0, TOKENS}, {CardKind::Tokens, 0, 0, H(3, 0), 0, 1, 0, TOKENS},
    // your owl
    {CardKind::Owl, 0, 0, H(8, 0), 3, 0, 0, OWL},      {CardKind::Owl, 0, 1, H(4, 1), 2, 0, 0, OWL},
    {CardKind::Owl, 0, 2, H(2, 0), 0, 0, 0, OWL},      {CardKind::Owl, 0, 0, H(7, 1), 1, 0, 0, OWL},
    {CardKind::Owl, 0, 1, H(6, 0), 3, 0, 0, OWL},      {CardKind::Owl, 0, 2, H(8, 0), 3, 1, 0, OWL},
    // what you listen to most
    {CardKind::Music, 0, 0, H(4, 1), 0, 0, 0, MUSIC},  {CardKind::Music, 0, 1, H(8, 1), 3, 1, 0, MUSIC},
    {CardKind::Music, 0, 2, H(7, 1), 2, 0, 0, MUSIC},  {CardKind::Music, 0, 0, H(2, 0), 1, 0, 0, MUSIC},
};
#undef H
int cardTemplates() { return (int)(sizeof(TEMPLATES) / sizeof(*TEMPLATES)); }
const CardTemplate& cardTemplate(int i) { return TEMPLATES[i < 0 || i >= cardTemplates() ? 0 : i]; }
Card cardFromTemplate(int i) {
  const CardTemplate& t = cardTemplate(i);
  Card c;
  c.kind = t.kind, c.layout = t.layout, c.design = t.design, c.look = t.look, c.deco = t.deco, c.size = t.size,
  c.order = t.order;
  return c;
}

const char* cardGroupName(int group) {
  static const char* const NAMES[GROUPS] = {"Work", "Events", "Personal", "Kids", "Links and notes", "Tokens", "My owl", "Top tracks"};
  return NAMES[group < 0 || group >= GROUPS ? 0 : group];
}

const char* cardKindName(CardKind kind) {
  static const char* const NAMES[] = {"Business card", "Website", "Email", "Note", "Tokens", "My owl", "Top tracks"};
  return NAMES[(int)kind < (int)CardKind::COUNT ? (int)kind : 0];
}
const char* cardStarterTitle(CardKind kind) { return cardKindName(kind); }
const char* cardLookName(int look) { return cardPalette(look).name; }
const char* cardToneName(int look) { return look % 2 ? "Dark" : "Light"; }
const char* cardDecoName(int deco) {
  static const char* const NAMES[DECOS] = {"Plain", "Band", "Stripe", "Dots"};
  return NAMES[deco < 0 || deco >= DECOS ? 0 : deco];
}
const char* cardLayoutName(int layout) {
  static const char* const NAMES[LAYOUTS] = {"Text left", "Code only", "Text right"};
  return NAMES[layout < 0 || layout >= LAYOUTS ? 0 : layout];
}
const char* cardSizeName(int size) {
  static const char* const NAMES[SIZES] = {"Medium", "Large", "Small"};
  return NAMES[size < 0 || size >= SIZES ? 0 : size];
}
int cardDesigns(CardKind kind) {
  return kind == CardKind::Contact ? DESIGNS : kind == CardKind::Tokens || kind == CardKind::Owl || kind == CardKind::Music ? 3 : 1;
}
const char* cardDesignName(CardKind kind, int design) {
  static const char* const CONTACT[DESIGNS] = {"Classic", "Details", "Name only", "Vertical", "Name tag"};
  static const char* const TOKENS[] = {"Counter", "Meter", "Badge"};
  static const char* const OWL[] = {"Portrait", "Stats", "Sticker"};
  static const char* const MUSIC[] = {"Top three", "Number one", "Artists"};
  int d = design < 0 || design >= cardDesigns(kind) ? 0 : design;
  return kind == CardKind::Tokens ? TOKENS[d] : kind == CardKind::Owl ? OWL[d] : kind == CardKind::Music ? MUSIC[d] : CONTACT[d];
}

static std::string lower(std::string t) {
  std::transform(t.begin(), t.end(), t.begin(), [](unsigned char c) { return (char)tolower(c); });
  return t;
}

bool cardTemplateMatches(int i, const char* query) {
  std::string q = lower(trimmed(query));
  if (q.empty()) return true;
  const CardTemplate& t = cardTemplate(i);
  const std::string words[] = {cardKindName(t.kind), cardDesignName(t.kind, t.design), cardLookName(t.look),
                               cardToneName(t.look), cardDecoName(t.deco), cardLayoutName(t.layout)};
  for (const std::string& w : words)
    if (lower(w).find(q) != std::string::npos) return true;
  return false;
}
