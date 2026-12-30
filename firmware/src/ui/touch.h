// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The finger, and the pretend one of the USB test commands.
#pragma once
#include <lvgl.h>

void touchBegin();
void touchRead(lv_indev_data_t* data);  // where it is now
bool touchDown();         // a finger is on the glass
bool touchHeld();         // what the library was last told. A tap is only handled once it has been told of the release
void touchDrop();         // the touch going on is not also a tap
void touchSwallow(bool on);  // the touch that wakes the screen presses nothing
bool touchSwallowed();
bool touchOnSaver();      // a pretend tap came while a screensaver was on; asking clears it
