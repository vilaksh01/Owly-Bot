// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The icons of the apps: one object on a round, each in a colour of its own (core/look/app_tone.h). On e-paper they are the
// plain ones, in ink. Icons elsewhere, in rows and switches, stay plain too (iconTile in ui_kit.h).
#pragma once
#include "ui/ui_kit.h"

// `name` gives an app that has only the code icon a hue of its own.
lv_obj_t* appTile(lv_obj_t* parent, int x, int y, int size, Icon icon, const char* name = nullptr);
