// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// One agent session up close. A line saying how it stands, then tabs: what it is doing as a chain
// of steps, the files and commits, and the keys (stop, steer, recap, copy, open, ping me).
#pragma once
#include <Arduino.h>
#include <lvgl.h>

#include "core/state.h"

// How a session is described wherever it appears.
const char* sessionWord(const Session& s);    // "Working", "Needs you", "Finished"...
String sessionName(const Session& s);         // the project
String sessionElapsed(const Session& s);      // "4:12", or "" if unknown
bool sessionCalls(const Session& s);          // wants your attention

void detailOpen(uint16_t conn, const String& sid);
bool detailShowing();              // false once the session has ended
void detailBuild(lv_obj_t* screen);
bool detailUpdate();               // changes only what differs; false if it has to be built again
void detailTick();                 // keeps the elapsed time moving
void detailForget();               // the screen is being rebuilt: drop widget pointers
bool detailBack();                 // handles Back; false if there is nothing to close
