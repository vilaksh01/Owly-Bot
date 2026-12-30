// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/data/cards.h"

#include <string.h>

#include <string>

#include <initializer_list>

#include "test/check.h"

TEST(cardTests) {
  Card c;
  CardLive none;
  CHECK(cardPayload(c, none).empty());  // a contact needs a name
  strcpy(c.name, "Ada Lovelace"), strcpy(c.org, "Analytical; Engines, Ltd"), strcpy(c.role, "Programmer");
  strcpy(c.phone, "+44 20 7946 0000"), strcpy(c.email, "ada@example.org"), strcpy(c.url, "example.org/ada");
  std::string v = cardPayload(c, none);
  CHECK(v.find("BEGIN:VCARD\nVERSION:3.0\nN:Lovelace;Ada;;;\nFN:Ada Lovelace\n") == 0);
  CHECK(v.find("ORG:Analytical\\; Engines\\, Ltd\n") != std::string::npos);  // ; and , are escaped
  CHECK(v.find("URL:https://example.org/ada\n") != std::string::npos && v.find("EMAIL:ada@example.org\n") != std::string::npos);
  CHECK(v.size() >= 9 && v.compare(v.size() - 9, 9, "END:VCARD") == 0);
  CHECK(cardFits(v));
  strcpy(c.name, "Yamada Taro"), c.order = 1;  // family name first, as in Japan, China and Korea
  CHECK(cardPayload(c, none).find("N:Yamada;Taro;;;\nFN:Yamada Taro\n") != std::string::npos);
  strcpy(c.name, "Kim"), c.order = 1;
  CHECK(cardPayload(c, none).find("N:Kim;;;;\n") != std::string::npos);
  c.order = 0;
  strcpy(c.name, "Madonna");  // one name: family only
  CHECK(cardPayload(c, none).find("N:Madonna;;;;\n") != std::string::npos);
  strcpy(c.note, "Met at the fair");
  CHECK(cardPayload(c, none).find("NOTE:Met at the fair\n") != std::string::npos);
  memset(c.note, 'x', 119);  // enough to overflow a code
  CHECK(!cardFits(cardPayload(c, none)));

  Card link;
  link.kind = CardKind::Link;
  CHECK(cardPayload(link, none).empty());
  strcpy(link.url, "  owly.dev/docs ");
  CHECK(cardPayload(link, none) == "https://owly.dev/docs");
  strcpy(link.url, "http://a.b");
  CHECK(cardPayload(link, none) == "http://a.b" && webAddress("tel:+1") == "tel:+1" && webAddress("").empty());

  Card mail;
  mail.kind = CardKind::Email;
  strcpy(mail.email, "nobody");
  CHECK(cardPayload(mail, none).empty());
  strcpy(mail.email, "me@example.org");
  CHECK(cardPayload(mail, none) == "mailto:me@example.org");

  Card note;
  note.kind = CardKind::Text;
  CHECK(cardPayload(note, none).empty());
  strcpy(note.note, " Hello\nthere ");
  CHECK(cardPayload(note, none) == "Hello\nthere");

  Card tok;
  tok.kind = CardKind::Tokens;
  CardLive live;
  CHECK(cardPayload(tok, live) == std::string(HOME_PAGE));  // unknown use is not claimed
  live.tokens = 1234567;
  strcpy(tok.name, "Sam");
  CHECK(cardPayload(tok, live) == std::string("Sam: 1.2M tokens in 5 h with Owly\n") + HOME_PAGE);
  strcpy(tok.url, "sam.dev");
  CHECK(cardPayload(tok, live).find("\nhttps://sam.dev") != std::string::npos);
  CHECK(tokenText(-1).empty() && tokenText(0) == "0" && tokenText(999) == "999" && tokenText(1000) == "1k" && tokenText(540999) == "540k");
  CHECK(tokenText(1000000) == "1.0M" && tokenText(9999999) == "9.9M" && tokenText(12000000) == "12M");

  Card music;
  music.kind = CardKind::Music;
  CHECK(cardPayload(music, none).empty());  // no history: nothing is claimed
  CardLive heard;
  heard.tracks[0] = "Song A - Band", heard.tracks[1] = "Song B - Band", heard.trackCount = 2;
  CHECK(cardPayload(music, heard) == std::string("My top tracks\n1. Song A - Band\n2. Song B - Band\n") + HOME_PAGE);
  std::string longTitle(60, 'x');
  for (int i = 0; i < 5; i++) heard.tracks[i] = longTitle.c_str();
  heard.trackCount = 5;
  CHECK(cardFits(cardPayload(music, heard)));  // as many as the code can hold, never more
  Card owl;
  owl.kind = CardKind::Owl;
  CHECK(cardPayload(owl, none).empty());
  CardLive pet;
  pet.pet = "Hoot", pet.level = 3;
  CHECK(cardPayload(owl, pet) == std::string("Hoot, an Owly owl, level 3\n") + HOME_PAGE);

  // the code is drawn as big as the room allows, in whole pixels
  CHECK(qrModules(10) == 21 && qrModules(14) == 21 && qrModules(15) == 25 && qrModules(213) == 57 && qrModules(214) == 61 && qrModules(9999) == 0);
  CHECK(qrScale(213, 192) == 3 && qrScale(100, 192) == 4 && qrScale(10, 192) == 5 && qrScale(100, 192, 3) == 3 && qrScale(412, 100) == 1 && qrScale(9999, 192) == 0);
  CHECK(57 * qrScale(213, 192) <= 192 && 21 * qrScale(10, 192) <= 192);

  // every palette can be read: words on paper, the accent beside them, and the code on its plate
  for (int look = 0; look < LOOKS; look++) {
    const CardPalette& p = cardPalette(look);
    CHECK(contrastRatio(p.text, p.bg) >= 7.0);
    CHECK(contrastRatio(p.dim, p.bg) >= 4.5);
    CHECK(contrastRatio(p.accent, p.bg) >= 4.5);  // as large text and as a small mark
    CHECK(contrastRatio(qrInk(look), qrPlate(look)) >= 7.0);
    CHECK(qrInk(look) == p.qrInk && qrPlate(look) == p.qrPlate && cardLookName(look) == std::string(p.name));
  }
  CHECK(std::string(cardPalette(99).name) == "Neutral" && std::string(cardDecoName(2)) == "Stripe" && std::string(cardDecoName(9)) == "Plain");
  CHECK(std::string(cardToneName(0)) == "Light" && std::string(cardToneName(3)) == "Dark" && std::string(cardLookName(5)) == "Orange");
  CHECK(std::string(cardLayoutName(2)) == "Text right" && std::string(cardSizeName(1)) == "Large" && cardDesigns(CardKind::Contact) == 5 && cardDesigns(CardKind::Owl) == 3 && cardDesigns(CardKind::Music) == 3);
  CHECK(cardTemplates() >= 38);
  int perGroup[GROUPS] = {};
  for (int i = 0; i < cardTemplates(); i++) perGroup[cardTemplate(i).group]++;
  for (int g = 0; g < GROUPS; g++) CHECK(perGroup[g] >= 4);  // every heading has something under it
  CHECK(std::string(cardGroupName(1)) == "Events" && std::string(cardGroupName(99)) == "Work");
  for (int i = 0; i < cardTemplates(); i++) {
    const CardTemplate& t = cardTemplate(i);
    CHECK((int)t.kind < (int)CardKind::COUNT && t.layout < LAYOUTS && t.design < cardDesigns(t.kind) && t.look < LOOKS && t.deco < DECOS && t.size < SIZES && t.order < 2);
    Card c = cardFromTemplate(i);
    CHECK(c.kind == t.kind && c.look == t.look && c.deco == t.deco && !c.title[0]);  // the list names it by its kind until you give it a title
  }
  CHECK(cardFromTemplate(-5).kind == cardTemplate(0).kind);
  int all = 0, owls = 0, midnight = 0, misses = 0;
  for (int i = 0; i < cardTemplates(); i++) {
    all += cardTemplateMatches(i, ""), all += cardTemplateMatches(i, "  ");
    owls += cardTemplateMatches(i, "OWL");
    midnight += cardTemplateMatches(i, "violet");
    misses += cardTemplateMatches(i, "zzzz");
  }
  CHECK(all == 2 * cardTemplates() && owls == 6 && midnight >= 3 && misses == 0);
  int firstTokens = 0;
  while (cardTemplate(firstTokens).kind != CardKind::Tokens) firstTokens++;
  CHECK(cardTemplateMatches(firstTokens, "tokens") && cardTemplateMatches(firstTokens, "counter") && !cardTemplateMatches(0, "tokens"));
  CHECK(contrastRatio(0x000000, 0xFFFFFF) > 20.9 && contrastRatio(0xFFFFFF, 0xFFFFFF) == 1.0);
  CHECK(std::string(cardKindName(CardKind::Contact)) == "Business card" && cardDesigns(CardKind::Link) == 1 && cardDesigns(CardKind::Owl) == 3);
}

TEST(wordsOnACardCannotBreakItsCode) {
  Card c;
  CardLive none;
  strcpy(c.name, "A\\B\nC\x01" "D");  // each would end or damage a line of the contact
  CHECK(cardPayload(c, none).find("\nFN:A\\\\B\\nCD\n") != std::string::npos);
  CHECK(!cardFits("") && cardFits(std::string(CODE_MAX, 'x')) && !cardFits(std::string(CODE_MAX + 1, 'x')));
}

TEST(aCardFromDamagedStorageStillDraws) {
  CHECK(&cardPalette(-1) == &cardPalette(0) && &cardPalette(LOOKS) == &cardPalette(0));
  CHECK(&cardTemplate(-1) == &cardTemplate(0) && &cardTemplate(cardTemplates()) == &cardTemplate(0));
  CHECK(cardGroupName(-1) == cardGroupName(0) && cardGroupName(GROUPS) == cardGroupName(0));
  for (int k = 0; k < (int)CardKind::COUNT; k++) {
    CardKind kind = (CardKind)k;
    CHECK(cardDesignName(kind, -1) == cardDesignName(kind, 0));
    CHECK(cardDesignName(kind, cardDesigns(kind)) == cardDesignName(kind, 0));
  }
  Card c;
  c.kind = CardKind::COUNT;
  CHECK(cardPayload(c, CardLive()).empty());
}

TEST(eachKindNamesItsOwnDesigns) {
  CHECK(!strcmp(cardDesignName(CardKind::Contact, 4), "Name tag") && !strcmp(cardDesignName(CardKind::Tokens, 1), "Meter"));
  CHECK(!strcmp(cardDesignName(CardKind::Owl, 2), "Sticker") && !strcmp(cardDesignName(CardKind::Music, 0), "Top three"));
}
