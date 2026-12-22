// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The storage cards of Settings and Files: each volume with a bar split into its parts, and a key.
#pragma once
#include <lvgl.h>

// One card for the flash inside and one for the SD card (or "No SD card"). A handler makes its card
// something to tap; pass nullptr for a card that only informs.
void storageCards(lv_obj_t* list, lv_event_cb_t openInside, lv_event_cb_t openCard);
