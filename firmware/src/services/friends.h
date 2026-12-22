// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Meeting other Owlys: says who is nearby, finds them and passes waves between them. Off
// unless the owner turns it on.
#pragma once
#include "core/friend_card.h"

void friendsPoll();                               // call from loop()
void friendsHear(const OwlCard& card, int rssi);  // one was heard
void friendsScan();                               // the finding screen
int friendsMet();                                 // different owls met so far
void friendsForget();
bool friendsShowing();                            // one of its screens is up
void friendsKey(int circle);                      // left and middle close it, right waves
