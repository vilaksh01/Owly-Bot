// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The scripts on the card: reading and changing the files. Call from loop() only.
#pragma once
#include <Arduino.h>

#include "core/text/script_text.h"

bool libraryLoad(const String& file, Lines& lines);
bool librarySave(const String& file, const Lines& lines);  // the old copy stays until the new one is written
bool libraryExists(const String& file);
bool libraryRemove(const String& file);
bool libraryRename(const String& file, const String& to);  // false if `to` is taken
