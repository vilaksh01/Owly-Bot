// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Wallpapers. Choice 0 is the plain background; then designs drawn in the theme's colour, the
// photographs built into the firmware (assets/walls), and your own from /owly/wallpapers.
#pragma once
#include <Arduino.h>
#include <lvgl.h>

const int WALL_WIDTH = 320, WALL_HEIGHT = 240;
const int THUMB_WIDTH = 96, THUMB_HEIGHT = 72;

int wallCount();
String wallName(int choice);
int wallFirstPicture();  // the choices from here to wallCount() are photographs
void wallRescan();       // the card's pictures may have changed

// Paints a choice at full strength into 320 x 240 pixels, in the display's byte order.
// False if it cannot be read, leaving `out` black.
bool wallPaint(int choice, uint16_t* out);

// The chosen wallpaper, toned down so text and controls read over it. Null for plain.
const lv_image_dsc_t* wallBackdrop();

// A small picture of a choice, for choosing. Null if it cannot be made.
const lv_image_dsc_t* wallThumb(int choice);
