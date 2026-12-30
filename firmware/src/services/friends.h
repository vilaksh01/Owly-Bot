// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Meeting other Owlys: says who is nearby and passes waves between them. Off unless the owner turns it on. The screens are
// in ui/views/friends_view.cpp.
#pragma once
#include "core/owl/friend_card.h"

struct Meeting {
  OwlCard card;
  int rssi;
  bool waved;
};

void friendsPoll();                               // call from loop()
void friendsHear(const OwlCard& card, int rssi);  // one was heard
bool friendsNews(Meeting& meeting);               // true, once, when an owl has come near or waved
int friendsNear(Meeting* list, int most);         // who is about now
void friendsLook(bool on);                        // listen harder, and tell only of waves
void friendsWave();                               // they see the count change
int friendsMet();                                 // different owls met so far
void friendsForget();
