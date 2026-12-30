// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The icons, and the round tiles and badges they sit on.
#pragma once
#include <Arduino.h>
#include <lvgl.h>

enum class Icon : uint8_t {
  Inbox, Agents, Remote, Mic, Folder, Play, Owl, Settings, Apps, Sun, Speaker, Bell, Battery, Card, Info,
  Bluetooth, Text, Wave, Calc, Timer, Code, Wifi, Torch, Moon,
  Dice, Ball, Pencil, Heart, Star, Clock, Check, Wallet, Camera,
  Cloud, Partly, Fog, Rain, Snow, Storm,  // the weather, from the sky of core/data/weather.h
  Globe, Chat, Qr, Palette,
  // The owl on a postage stamp, with something of its own on its chest: nothing, a bow tie, a globe, a letter, a
  // note, a coin, a song. The stamps stand for the kinds of card.
  StampTie, StampGlobe, StampMail, StampNote, StampCoin, StampMusic,
  Computer
};
// The icon a card app asks for by name ("dice", "ball", "game"...). False, and no change, if unknown.
bool iconByName(const char* name, Icon& icon);
void drawIcon(lv_layer_t* layer, Icon icon, float cx, float cy, float k, uint32_t ink, uint32_t cut);
// A round icon: monochrome by default, red only where it matters.
lv_obj_t* iconTile(lv_obj_t* parent, int x, int y, int size, uint32_t colour, Icon icon);
// An icon on its own, in this ink, on a card.
lv_obj_t* glyph(lv_obj_t* parent, int x, int y, int size, uint32_t ink, Icon icon);
// The same in a colour of the app's own choosing: white or black ink, whichever reads.
lv_obj_t* colourTile(lv_obj_t* parent, int x, int y, int size, uint32_t colour, Icon icon);
// Who a message is from, as a round badge: a drawing for Owly's own, else the app's initial.
// One colour with the theme; the accent only when it is calling for you.
lv_obj_t* appBadge(lv_obj_t* parent, int x, int y, int size, const String& app, bool urgent);
