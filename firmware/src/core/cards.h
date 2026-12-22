// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Cards: what the QR code on Owly's screen says, for a business card, a website, an email address, a note,
// your token use or your owl; and how to keep it scannable. No hardware here, so it is tested on a computer.
#pragma once
#include <stdint.h>
#include <string>

enum class CardKind : uint8_t { Contact, Link, Email, Text, Tokens, Owl, Music, COUNT };

struct Card {
  CardKind kind = CardKind::Contact;
  uint8_t layout = 0;  // 0 words left and code right, 1 the code as big as the screen allows, 2 code left and words right
  uint8_t design = 0;  // which arrangement of the words and numbers; each kind has up to three
  uint8_t look = 0;    // the colours of the whole card: an index into the palettes below
  uint8_t deco = 0;    // what is drawn on it: nothing, a band, a stripe, bubbles or confetti
  uint8_t size = 0;    // the words: 0 medium, 1 large, 2 small
  uint8_t order = 0;   // 0 the name is given name first, 1 family name first (the order in East Asia)
  char title[20] = "", name[32] = "", role[32] = "", org[32] = "", phone[24] = "", email[48] = "", url[72] = "",
       note[120] = "";
};

// What the Tokens and Owl cards add to the code: only what is really known.
struct CardLive {
  const char* pet = "";
  int level = 0;
  int32_t tokens = -1;  // used in the last five hours, -1 = not known
  const char* tracks[5] = {};  // "Title - Artist", most listened first, for the Top tracks card
  int trackCount = 0;
};

const int MAX_CARDS = 8;
const int CODE_MAX = 213;  // bytes that still make a code a phone can read from a screen (QR version 10, level M)
const int HUES = 9;           // neutral and eight colours
const int LOOKS = HUES * 2;   // a hue in a light or a dark tone: look = hue * 2 + tone
const int DECOS = 4;
const int DESIGNS = 5;
const int LAYOUTS = 3;
const int SIZES = 3;
extern const char* const HOME_PAGE;  // what a Tokens or Owl card points to when you gave no address

// "" when there is nothing to say yet (a Contact needs a name, a Link an address, and so on).
std::string cardPayload(const Card& card, const CardLive& live);
bool cardFits(const std::string& payload);
// How many modules wide the code will be, and the largest whole number of pixels per module that fits in `room`.
int qrModules(int bytes);
int qrScale(int bytes, int room, int most = 5);
// A palette: the card's paper, its words, its accent, and the two colours of its code. Every palette is made from
// a hue at fixed lightness and chroma steps (core/colour.h), so they agree with one another, and each pair that has
// to be read (words on paper, code on plate) is checked in the tests, for every palette.
struct CardPalette {
  const char* name;
  uint32_t bg, text, dim, accent, qrInk, qrPlate;
};
const CardPalette& cardPalette(int look);
uint32_t qrInk(int look);
uint32_t qrPlate(int look);
double contrastRatio(uint32_t a, uint32_t b);  // WCAG's

// Ready-made starting points: a kind with a layout, a design, a palette and a decoration chosen to go together.
struct CardTemplate {
  CardKind kind;
  uint8_t layout, design, look, deco, size, order;
  uint8_t group;  // where it is listed: work, events, personal, kids, or its own kind
};
const int GROUPS = 8;
const char* cardGroupName(int group);  // English; the screen translates it
int cardTemplates();
const CardTemplate& cardTemplate(int i);
Card cardFromTemplate(int i);
// Whether a template fits a search: part of its kind, design, colour, tone or decoration, any case; "" fits all.
bool cardTemplateMatches(int i, const char* query);

const char* cardKindName(CardKind kind);  // English; the screen translates it
const char* cardStarterTitle(CardKind kind);
const char* cardLookName(int look);  // the hue: Neutral, Red, ...
const char* cardToneName(int look);  // Light or Dark
const char* cardDecoName(int deco);
const char* cardLayoutName(int layout);
const char* cardSizeName(int size);
const char* cardDesignName(CardKind kind, int design);
int cardDesigns(CardKind kind);  // how many arrangements it has
std::string tokenText(int32_t tokens);  // "1.2M", "540k", "820"
std::string webAddress(const char* text);  // adds https:// when there is none; "" for nothing
std::string vcardText(const char* text);   // escaped as a vCard asks

// Kept on the device (core/cards_store.cpp)
void cardsLoad();
void cardsHold();  // until a restart, changes stay in memory: demo mode must not write over your cards
int cardCount();
const Card& cardAt(int i);
bool cardSet(int i, const Card& card);  // i == cardCount() adds one; false when full
void cardRemove(int i);
