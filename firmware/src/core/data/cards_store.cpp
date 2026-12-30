// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include <Preferences.h>

#include "core/data/cards.h"

static Card cards[MAX_CARDS];
static int count = 0;

static String key(int i) { return String("card") + i; }

static void sanitise(Card& c) {
  if ((int)c.kind >= (int)CardKind::COUNT) c.kind = CardKind::Contact;
  c.layout %= LAYOUTS, c.design %= DESIGNS, c.look %= LOOKS, c.deco %= DECOS, c.size %= SIZES, c.order %= 2;
  if (c.design >= cardDesigns(c.kind)) c.design = 0;
  char* all[] = {c.title, c.name, c.role, c.org, c.phone, c.email, c.url, c.note};
  size_t size[] = {sizeof(c.title), sizeof(c.name), sizeof(c.role), sizeof(c.org), sizeof(c.phone), sizeof(c.email), sizeof(c.url), sizeof(c.note)};
  for (int i = 0; i < 8; i++) all[i][size[i] - 1] = 0;  // a damaged entry must still end
}

void cardsLoad() {
  Preferences p;
  p.begin("owly", true);
  count = 0;
  for (int i = 0; i < MAX_CARDS; i++) {
    if (p.getBytesLength(key(i).c_str()) != sizeof(Card)) break;
    p.getBytes(key(i).c_str(), &cards[count], sizeof(Card));
    sanitise(cards[count]);
    count++;
  }
  p.end();
}

int cardCount() { return count; }
const Card& cardAt(int i) {
  static const Card none;
  return i >= 0 && i < count ? cards[i] : none;
}

static bool held = false;
void cardsHold() { held = true; }

static void keepAll(int from) {
  if (held) return;
  Preferences p;
  p.begin("owly", false);
  for (int i = from; i < MAX_CARDS; i++) {
    if (i < count) p.putBytes(key(i).c_str(), &cards[i], sizeof(Card));
    else p.remove(key(i).c_str());
  }
  p.end();
}

bool cardSet(int i, const Card& card) {
  if (i < 0 || i > count || i >= MAX_CARDS) return false;
  cards[i] = card;
  sanitise(cards[i]);
  if (i == count) count++;
  keepAll(i);
  return true;
}

void cardRemove(int i) {
  if (i < 0 || i >= count) return;
  for (int k = i; k + 1 < count; k++) cards[k] = cards[k + 1];
  count--;
  keepAll(i);
}
