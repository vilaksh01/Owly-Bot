// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The SD card. Files are read and written through disk() in core/store.h, which main.cpp gives this drive. A board without a
// card can give it the flash inside instead: any file system of the Arduino core will do.
#pragma once
#include "core/store.h"

extern const Drive CARD;

bool cardMount(int mhz);  // again, at another speed, to test the card
int cardType();
