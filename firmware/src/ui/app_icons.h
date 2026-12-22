// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The face a card app shows in the gallery. An app chooses it in one of two ways:
//   - a picture beside it: /owly/apps/<name>.png (square, 66 px or larger, up to 256 px);
//   - comment lines at the top of the script: "-- icon: dice" and "-- colour: #FF5A1F".
// With neither it gets the code icon. "-- by: your name" puts you under it in Settings > Apps.
#pragma once
#include <Arduino.h>
#include <lvgl.h>

String appAuthor(const String& path);  // who made it, from "-- by: name" at the top of the file, or ""
void appIconsForget();  // the card or the theme may have changed: read everything again
// Draws the icon of /owly/apps/<file> as a round tile of APP_ICON_SIZE. `slot` is the app's
// position in the list (0 .. APP_ICON_SLOTS-1); its picture is kept until appIconsForget().
void appIconTile(lv_obj_t* parent, int x, int y, int slot, const String& file, int size = 66);  // 66 is APP_ICON_SIZE

const int APP_ICON_SIZE = 66, APP_ICON_SLOTS = 24;
